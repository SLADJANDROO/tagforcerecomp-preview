# EU small state-word and record helpers

Source: `decomp/libduel_eng/small_state_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small functions over global state words and player records. Names describe verified data flow only; the
game-level meaning of the globals and steps is not claimed. Callees are identified by address. "Reference" is the packed
card reference of `packed_reference.h`.

| Address | Swap | Behaviour |
|---|---|---|
| `09E91FA0` | `RunStepWithPendingWords09E91FA0` | Calls `09E91D28(word 09F7D4DC, word 09F7D4BC, a1 ? 2 : a0, a2)`, clears the word at `09F7D4C8` and returns 1. |
| `09ED2FA4` | `OwnerWordMinusSearchHit09ED2FA4` | `found = 09F4A888(a1, reference nine-bit value)`; returns the owner's player-record word at `+0xC` minus 1 when `found >= 0`, else the word. |
| `09F03C14` | `PairCheckGate09F03C14` | With the state structure at the pointer word `09F7866C` (owner = bit 0 of byte `+2`): side equal to its owner: 0; kind `0xB`: `0x800`; kind below `0xB`: `0x800` when `09EB4778(state, side, kind + amount)` is nonzero, else 0; kinds above: 0. |
| `09E9964C` | `AccumulateOrCount09E9964C` | When words `09F7D4FC` (nonzero), `09F7D500` (equals `a0`) and `09F7D504` (equals 3) hold, adds `a2` to the halfword at `09F7D50E` (no call). Otherwise returns `09E99404(a0, 3, a1 & 0xFFFF, a2 & 0xFFFF)`. |
| `09F12744` | `ReferenceSideMatches09F12744` | Requires `09EB471C(ref, side)` nonzero. Reference mode byte `+7`: 1 -> side equals owner; 0 -> side differs from owner; other values -> 1. |
| `09F0BD30` | `CardIdClassOrLookup09F0BD30` | Card id `0x19EF` -> 4, `0x157E` -> 5; otherwise `09F0BC54(id)`: none -> 0, else 3 when the entry's halfword at `+6` is nonzero, else 2. |
| `09F39070` | `StageHalfwordsAndAppend09F39070` | Stores `a0..a3` as halfwords at `09F781D4`, sets bit 2 of byte `09F781D0`, clears byte `09F781DC` and tail-calls the queue append with the staged address. |
| `09F62C68` | `AppendHalfwordQuad09F62C68` | While the word `09F7E004` is 1 and the count word `09F7E008` is below `0x7FF` (signed), copies the four signed halfwords at `a0` into the 8-byte entry `count` of the table pointed to by `09F7E00C` (payload at `+4`) and increments the count. |
| `09E8CDB8` | `SetBlockFlags09E8CDB8` | Clears the four bytes at `09F788BC` and sets bits 6 and 7 of the byte at `09F788BA`. |
| `09F437D0` | `SetPlayerStateFlag09F437D0` | Sets (`a2 != 0`) or clears bit `a1 & 31` of the player's state-flags word (`DuelPlayerStateFlags::flags`, record `+0x11C`). |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/small_state_steps/native_driver.cpp decomp/libduel_eng/small_state_steps.cpp -o /tmp/small_state_steps.so
python3 tools/test/tf1effects/small_state_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/small_state_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch (gate words, kinds,
reference modes, queue count/capacity), two module bases, 8,192 comparisons per root; each native callee is a controlled
double entered at most once, and guest memory is compared after every run together with all registers and HI/LO at the
boundary and at exit; every instruction offset of every root is visited. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. The queue table pointer and
pointer-valued inputs are kept inside mapped, aligned guest memory. A Linux replay shows no regression; it does not
reach these functions, and the Windows gate has not been run.
