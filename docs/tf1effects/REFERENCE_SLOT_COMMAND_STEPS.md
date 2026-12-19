# EU reference-slot command steps (six functions)

Six 208–236 byte EU `libduel_eng` steps that act only while the field slot a reference names still holds the
value the reference carries, then queue a command through an already-swapped callee. Base is `09E6B800`; player
records start at `09F79CEC` (stride `0xFAC`), field slots at record `+0x30` (stride 20). The shared decoding
(`PackedReference`, `FieldSlotView`) lives in the new `packed_reference.h`, built on the existing `slot_value.h` and
`duel_step_access.h` helpers; the scratch-register helper (`leaveResidue`, MIPS register names) is in `scratch_residue.h`.

Packed reference (6 bytes): card id; halfword with bit 0 player, bits 1..5 slot, bits 6..11 kind; halfword with bit 2
a flag and bits 6..14 a nine-bit value. The slot's nine-bit value is
`(bits 6..13 of the halfword at +2) * 2 + bit 5 of the byte at +1`.

| EU root | Offset | Bytes | Replacement | Behaviour (all return 0) |
| --- | --- | --- | --- | --- |
| 09EE8668 | 7CE68 | 208 | QueueCommandStep09EE8668 | value matches and the slot's +8 halfword is nonzero: `QueueCommand3A` (`09F30664`) with (player, slot, turn count `09F7D464` + 1 + (turn player = player)) |
| 09EF66A4 | 8AEA4 | 216 | QueueCommandStep09EF66A4 | same checks: `QueueCommand36` (`09F2CCB4`) with (player, slot, card id, 18, 300 × halfword at +8 of the reference) |
| 09EF1730 | 85F30 | 224 | QueueCommandStep09EF1730 | same checks: `QueueCommand36` with (player, slot, card id, `((turn player = player) + 1) << 4 \| 2`, 0) |
| 09EF1A38 | 86238 | 216 | QueueCommandStep09EF1A38 | override entry B (`09F77DA4`/`09F77DC0`): its slot holds the value expected for the side opposite entry A (`09F77DD8 + 56 × (1 − A player)`) and +8 is nonzero: `QueueCommand36` (B player, B zone, card id, 2, 0) |
| 09F082BC | 9CABC | 236 | ResetStep09F082BC | block of override words chosen by whether `09F77DD8` equals the reference's value (second block 56 bytes on): its slot holds the expected value and the +6 halfword is zero: `09F2DCE4(reference, player, zone, 0, 1)` |
| 09F01C28 | 96428 | 208 | ResetStep09F01C28 | reference stored at +20 of a record (value in the low 9 bits of the halfword at +20, player bit 1 and slot bits 2..5 of the byte at +21): slot holds the value, +8 nonzero, +6 zero: `09F2DCE4(record, player, slot, 0, 0)` |

What the commands mean is not established from these functions, so the replacements are named by address.

## Readability and residue

Each step is written as its behaviour. `leave...Residue` and `leaveResidue(...)` calls only reproduce scratch registers the
originals leave behind; they use MIPS names (`v0`, `a0..a3`, `t0..t3`) and are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_slot_command_steps/native_driver.cpp decomp/libduel_eng/reference_slot_command_steps.cpp -o /tmp/reference_slot_command_steps.so
python3 tools/test/tf1effects/reference_slot_command_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_slot_command_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random registers and guest memory steered to both sides of every comparison (slot value, +8/+6 halfwords,
turn player, override words), two module bases, 8,192 comparisons per root; each native callee is a controlled double
entered at most once, compared (registers, HI/LO, memory) at the boundary and at exit; every instruction offset of
every root is visited. The run was repeated with undefined-behavior trap instrumentation and a deliberately changed
amount scale was detected at the call boundary. The override words are kept to player values 0/1, since the originals
index by them without a bound.
