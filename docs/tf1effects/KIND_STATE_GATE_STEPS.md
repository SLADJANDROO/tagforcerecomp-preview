# EU kind and pending-event gates

Source: `decomp/libduel_eng/kind_state_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small gates: card/kind dispatchers, opposing-owner record checks and four pending-event helpers that post or poll an
event through `09F62D88` (post: kind, flags, two arguments) and `09F62DD0` (poll: kind). Packed references follow
`packed_reference.h` (owner = bit 0 of byte `+2`, kind = halfword `+2` bits 6..11, mode field = byte `+3` bits 4..5). Names
describe verified data flow only; the game-level meaning of the callees, the record words and the event kinds is not
claimed. The posted-event counter is at `09F790D0`, its flag at `09F790CC`; event inputs are the halfwords at `09F788C0..`.

| Address | Swap | Behaviour |
|---|---|---|
| `09ED914C` | `CardStateForReference09ED914C` | Mode field 1 and kind 5: 2. Card id (halfword `+0`) `0x1694`: returns `09ED988C(reference)`; `0x1506`: returns `09ED91D4(reference)`; any other: 1. |
| `09EE313C` | `OpposingWordSetAfterChecks09EE313C` | `09ED3010(reference, second)` and `09ED3044(reference, second)` both nonzero: whether the opposing owner's record word `+0xC` is nonzero; otherwise 0. |
| `09EFB660` | `AnnounceTurnForOwner09EFB660` | Byte `+4` bit 2 clear and `09F2A3FC(owner, 2)` nonzero: calls `09F2BCEC(owner, halfword +0, (3 + whether it is the owner's turn) << 4 \| 1, 0)`. Returns 0. |
| `09EFBF30` | `FollowUpWhenIndexFound09EFBF30` | Kind `0x16` and `09F4A7A0(opponent, nine-bit value of the halfword at +0x14)` non-negative: calls `09F2E90C(opponent, same value)`. Returns 0. |
| `09F64AE0` | `PositiveRangeAnswer09F64AE0` | Argument below `0x29` (signed): whether `09F659B4(value, 0)` is positive. Otherwise whether `09F675B0(value, &local)` leaves a positive local word (zeroed first, on the guest stack). |
| `09EB42EC` | `PostEventOnce09EB42EC` | `09F62DD0(3)` nonzero: 1. Else with `09F7D4C0` zero: clears latch `09F7D4C4`, 0. With it nonzero and the latch clear: sets the latch, calls `09F62D88(3, 0, 0, 0)`, 1. Latch set: 1. |
| `09F40FB4` | `PostOrPollEvent1509F40FB4` | Counter 0: calls `09F62D88(0x15, flag bit 0x8000 of halfword 09F788C0, halfword 09F788C2, 0)` and increments the counter. Counter 1: `09F62DD0(0x15)` zero clears the flag word. Other values: nothing. |
| `09F41CFC` | `PostOrPollEvent3D09F41CFC` | Counter nonzero: `09F62DD0(0x3D)` zero clears the flag word. Counter 0: with halfword `09F788C2` zero first copies `09F7D464` to `09F7D468`; posts event `0x3D` with that halfword and increments the counter. |
| `09F41F88` | `PostEvent3EAndPoll09F41F88` | Counter 0: posts event `0x3E` (flag bit, halfword `09F788C2`, word from halfwords `09F788C4`/`09F788C6`) and increments the counter. Then `09F62DD0(0x3E)` zero clears the flag word. |
| `09EDC44C` | `FlagLookupForReference09EDC44C` | Owner's record word `+0x1C` below 2: 0. Kind `0x23`: 1. Otherwise 1 when `09F4D2B8(0x16CB)` or `09F4D2B8(0x16E4)` is nonzero, else 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers. `09EB42EC` shares one relocated `lui`
between two code paths; the test oracle pairs it explicitly.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/kind_state_gate_steps/native_driver.cpp decomp/libduel_eng/kind_state_gate_steps.cpp -o /tmp/kind_state_gate_steps.so
python3 tools/test/tf1effects/kind_state_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/kind_state_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most twice, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit. Limit: the doubles do not write guest
memory, so the local word of `09F64AE0` stays zero and its positive-local answer is covered only through the reading
path. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant was
detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
