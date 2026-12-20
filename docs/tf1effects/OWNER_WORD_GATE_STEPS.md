# EU owner word gates

Source: `decomp/libduel_eng/owner_word_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small gates that read a per-player record word, the special-mode word (`09F78788`), a duel global or a card/slot
table entry for a packed reference (`packed_reference.h`; owner = bit 0 of byte `+2`, kind = halfword `+2` bits 6..11,
mode = byte `+3` bits 4..5) and then answer directly, forward to another step or notify. Names describe verified data
flow only; the game-level meaning of the callees and record words is not claimed and they are identified by address or
offset.

| Address | Swap | Behaviour |
|---|---|---|
| `09EDB38C` | `PairCheckUnlessOwnerFlagSet09EDB38C` | Owner's record word `+0x10` nonzero: 1. Otherwise whether `09F24428(owner, halfword +0, 09F0FB94())` is nonzero. |
| `09EDE970` | `OwnerWordSetAfterChecks09EDE970` | `09ED3110(reference, second)` and `09ED3010(reference, second)` both nonzero: whether the owner's record word `+0xC` is nonzero; otherwise 0. |
| `09EDD7C8` | `RatingGateForReference09EDD7C8` | `09F4D13C(owner, halfword +0, byte +2 bits 1..5)` of 2 or more (signed), duel phase nonzero and `09F4C490(opponent, 0x178B, -1)` nonzero: 0. Every other outcome: 2. |
| `09EE0444` | `ForwardWhenOwnerWordSet09EE0444` | Owner's record word `+0x10` and `09ED30B8()` both nonzero: returns `09EDBDFC(reference, second)`; otherwise 0. |
| `09ED5A2C` | `StateCheckUnlessBlocked09ED5A2C` | `09F4C704(0x135D)` nonzero: 0. Kind `0x23`: 1. Otherwise whether `09ED2DCC(owner, 2, nine-bit value of halfword +4, 0, 0)` is nonzero. |
| `09EDB408` | `ForwardForOpposingReference09EDB408` | No second reference, or both with the same owner: 0. Otherwise, when `09F67950(card id of the second)` is nonzero or its mode field is zero: returns `09F4735C(second)`; else 0. |
| `09E6CAD8` | `NotifyWithSlotToggle09E6CAD8` | Calls `09F56DA8` and returns its value; when the slot halfword at record `+0x38 + 20 * slot` is zero it is 1 during the call and zero afterwards. |
| `09F16E38` | `CardMatchOrDerive09F16E38` | Entry word `n` of table `09F767AC`: 1 when the first argument equals its 13-bit id (bits 13..25). For `0x1716` returns `09F49E18(low 13 bits of the entry, 5)`, for `0x1698` the same with 2; otherwise 0. |
| `09EED280` | `SpecialModeNotifyPair09EED280` | Byte `+4` bit 2 set: 0. Mode word `0x7F`: `09E99478(bit 0 of halfword +8, 1, 0, 1)`, returns `0x7E`. Word `0x80`: `09E9964C(bit 0, 1, 1)`, returns `0x7F`. Otherwise 0. |
| `09EFB464` | `SpecialModeCommandForReference09EFB464` | Mode word `0x7F`: counter halfword `09F7D51C` equal to 6 gives `0x80`; otherwise `09F35970(reference, opponent, counter - 1)` and 0. Word `0x80`: `09E998C4(owner, byte +2 bits 1..5)`, returns `0x7F`. Otherwise 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/owner_word_gate_steps/native_driver.cpp decomp/libduel_eng/owner_word_gate_steps.cpp -o /tmp/owner_word_gate_steps.so
python3 tools/test/tf1effects/owner_word_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/owner_word_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay shows no regression; it
does not reach these functions, and the Windows gate has not been run.
