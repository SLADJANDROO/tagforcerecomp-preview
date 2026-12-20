# EU reference branch gates

Source: `decomp/libduel_eng/reference_branch_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small gates that branch on a packed reference (`packed_reference.h`; owner = bit 0 of byte `+2`, kind = halfword `+2`
bits 6..11, mode = byte `+3` bits 4..5) or on a duel global, and then answer directly, forward to another step or send a
command. Names describe verified data flow only; the game-level meaning of the callees is not claimed and they are
identified by address.

| Address | Swap | Behaviour |
|---|---|---|
| `09EDA93C` | `ForwardUnlessPhaseRejects09EDA93C` | Byte `+2` bits 1..5 below 5, or phase (`09F7D46C`) not 2, or `09F4C704(0x13F2)` nonzero: returns `09EDA614(reference, second argument)`; otherwise 2. |
| `09EDB2B8` | `ModeCodeForReference09EDB2B8` | Turn player (`09F7D460`) equal to the owner and `09ED3010()` and `09EB4918(reference)` both nonzero: 2. Otherwise 3 when the mode field is zero, else 0. |
| `09EE09B4` | `TableCodeForReference09EE09B4` | Kind 8 or 9, `09EB4918(reference)` equal to 1 and `09EB49C8(reference, table 09EC4464)` nonzero: 2; otherwise 0. |
| `09EECF74` | `NotifyOpponentWhenIdle09EECF74` | Byte `+4` bit 2 clear and `09F4EC5C(opponent, -1)` nonzero: calls `09E9970C(opponent, 0xFFFF, 1)`. Always returns 0. |
| `09F1E52C` | `SendWhenCardClassAccepted09F1E52C` | Class step `09F67948(card id of the side's key entry slot, 0x12EC)`; when nonzero returns `09F240B4(side, 0xB, slot)`, otherwise 0. |
| `09F61A5C` | `ResultWithScheduleFallback09F61A5C` | Result `09EF32C0(reference)`; special-mode word (`09F78788`) `0x7E` sets halfword `+0xE` to 1; a zero result with that halfword zero calls `09F28B88(reference, owner, 0x7D0)`. Returns the result. |
| `09ED6DA0` | `IndexFoundForIndirectKind09ED6DA0` | Kind `0x16`: 1. Kind 2 with `09ED30B8()` nonzero: whether `09F4A7A0(owner, nine-bit value of halfword +4)` is non-negative. Otherwise 0. |
| `09F4AD84` | `ResolveIndirectCard09F4AD84` | Card id (halfword `+0`, 13 bits) other than `0x1A74` is returned unchanged. For `0x1A74`: replacement `09F469A8(reference, 0x1A74)`; `0x1A74` again when it is -1 or `09F4FAEC(replacement)` is nonzero, else the replacement. |
| `09E72878` | `KeyCheckAnswersZero09E72878` | Index `09E7DEB0(side, table 09E727A0, 1, 1)` negative: 0. Otherwise 1 when `09E6DF2C(side, 1, card id of the side's key entry at the index)` is zero, else 0. |
| `09EB31A4` | `PostEventWhenPendingClear09EB31A4` | Pending word `09F7D468` equal to `0xFFFF` and `09F5BC74()` zero: stores word `09F7D464` into the pending word and calls `09F38F00(event, 0, 0, 0)` with event `0xB`, or `0x800B` when the word at `09F77884` is nonzero. When the early exits are taken no result is produced (the caller's `v0` is left as is). |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_branch_gate_steps/native_driver.cpp decomp/libduel_eng/reference_branch_gate_steps.cpp -o /tmp/reference_branch_gate_steps.so
python3 tools/test/tf1effects/reference_branch_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_branch_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay shows no regression; it
does not reach these functions, and the Windows gate has not been run.
