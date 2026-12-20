# EU reference forward gates

Source: `decomp/libduel_eng/reference_forward_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small gates that forward a packed reference (`packed_reference.h`; owner = bit 0 of byte `+2`, kind = halfword `+2`
bits 6..11) or a value to another step under a kind, mode, count or range condition. Names describe verified data flow
only; the game-level meaning of the callees and globals is not claimed and they are identified by address. The
special-mode word is `09F78788`. "Second argument" is the caller's second register argument, passed through unchanged.

| Address | Swap | Behaviour |
|---|---|---|
| `09EDF944` | `ForwardWhenOwnerCountBelowTwo09EDF944` | Byte `+0x16` bits 2..3 zero and `09F4DB54(owner)` below 2 (signed): returns `09ED4084(reference, second argument)`; otherwise 0. |
| `09EED130` | `ScheduleWhenQueued09EED130` | Bit 2 of byte `+4` clear and `09F2A3FC(owner, 1)` nonzero: calls `09F299CC(opponent, 0x3E8)`. Always returns 0. |
| `09F021D8` | `SpecialModeForward09F021D8` | Special-mode word `0x7F`: calls `09EE55C8(reference, second argument)` and returns 0. Word `0x80`: calls `09F2BCEC(opponent, card id of the reference, 5, halfword at the second argument)` and returns `0x7F`. Otherwise 0. |
| `09F114E4` | `ForwardUnlessSlotPairRejects09F114E4` | Slot (third argument) 5 or more, or `09F49CA0(second, slot)` nonzero: returns `09ED5AB0(first, second, slot)`; otherwise 0. |
| `09F5C1EC` | `SpecialModeCountdown09F5C1EC` | Word `0x7F`: calls `09E99478(owner, 1, 0, 0)` and returns 0. Word `0x80`: returns `0x7F` when `09EE38D8` is nonzero. Otherwise 0. |
| `09ED95D4` | `IndexFoundForReference09ED95D4` | Kind 2 and `09ED30B8(reference)` nonzero: whether `09F4A7A0(owner, nine-bit value of halfword +4)` is non-negative. Otherwise 0. |
| `09EE2EA4` | `ForwardUnlessListed09EE2EA4` | Kind `0x23`, or `09F4DC3C(owner, table 09F67B20)` zero: returns `09ED319C(reference, second argument)`; otherwise 0. |
| `09F62E58` | `RangeCheckedForwardA09F62E58` | With the second argument `v`: when `v & 0xFFFE0000` is zero `v = 09F678C8(v)`; returns `09F675F0(first argument, v)`. |
| `09F62E98` | `RangeCheckedForwardB09F62E98` | Same, forwarding to `09F67600`. |
| `09F0BC94` | `SelectorMatchesLimitStep09F0BC94` | Selector (first argument) below `0x15` (signed): whether it equals `09F678F0(second argument)`. Otherwise returns `09F67948()`. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_forward_gate_steps/native_driver.cpp decomp/libduel_eng/reference_forward_gate_steps.cpp -o /tmp/reference_forward_gate_steps.so
python3 tools/test/tf1effects/reference_forward_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_forward_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit; every instruction offset of every
root is visited. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant
was detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
