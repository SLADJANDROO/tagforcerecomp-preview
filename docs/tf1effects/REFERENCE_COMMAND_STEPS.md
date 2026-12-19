# EU reference-validating command steps (09EF0A24, 09EE7540)

Two EU `libduel_eng` steps that take a packed card reference, check it against its field slot and queue
command 0x36 through already-swapped callees. Base is `09E6B800`; player records start at `09F79CEC` (stride
`0xFAC`), field slots at record `+0x30` (stride 20).

Packed reference (6 bytes): card id; halfword with bit 0 player, bits 1..5 slot, bits 6..11 kind; halfword with
bit 2 a flag and bits 6..14 a nine-bit value. The slot's own nine-bit value is
`(bits 6..13 of the halfword at +2) * 2 + bit 5 of the byte at +1`.

| EU root | Offset | Bytes | Replacement | Behaviour |
| --- | --- | --- | --- | --- |
| 09EF0A24 | 85224 | 320 | QueueCommandStep09EF0A24 | flag clear, value equal to the slot's, kind 18..20, target-override player A (`09F77DA0`) not the reference's player, and `FindSourceKind(A player, A zone)` (`09F459DC`) zero: `QueueCommand36UnlessPredicate` (`09F2CCE4`) with the reference, A player, A zone, player/slot and source 7. Returns 0 |
| 09EE7540 | 7BD40 | 324 | QueueCommandStep09EE7540 | value equal to the slot's and `ResolveAndValidateFieldOperand(ref, 0, &out)` (`09F0E974`) nonzero: `QueueCommand36` (`09F2CCB4`) with the operand's low two bytes, the player/slot, mode `(6, or 7 for card ids 6812/6219/6159/6143/5794/4675) | 0x10`. Returns 0 |

What the commands mean is not established here, so the replacements are named by address.

## Readability and residue

Each step is written as its behaviour. Code that only reproduces scratch registers the original leaves behind
(needed for register-exact parity at call boundaries and exits) lives in `leave...Residue` functions that say which
register holds what; those registers are not claimed to be observable by any caller.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_command_steps/native_driver.cpp decomp/libduel_eng/reference_command_steps.cpp -o /tmp/reference_command_steps.so
python3 tools/test/tf1effects/reference_command_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_command_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random registers and guest memory steered to both sides of every comparison (flag, value, kind, player, card
id), two module bases, 8,192 comparisons per root. The native callees are controlled doubles entered at most once;
registers (including HI/LO) and memory are compared at each boundary and at exit; all instruction offsets of both
roots are visited. The run was repeated with undefined-behavior trap instrumentation and a deliberately changed
source code was detected at the call boundary.

## Reading the command coordinate

Both entries now use the same six-byte reference and field-slot decoder
as the later slot commands in `packed_reference.h`. The reference encodes
player 1 and slot 3 as 7 in its low six coordinate bits. Command 0x36
instead consumes `0x0301`. Build that coordinate after the source lookup
or operand resolution. The callback may have changed the reference.
