# EU reference dispatchers

Source: `decomp/libduel_eng/reference_dispatch_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small functions over a packed reference (`packed_reference.h`; owner = bit 0 of byte `+2`, kind = halfword `+2` bits
6..11): gates that forward the reference to another step, phase and special-mode checks, and owner-relative count
comparisons. Names describe verified data flow only; the game-level meaning of the callees and globals is not claimed
and they are identified by address. The special-mode word is `09F78788`, the phase word `09F7D46C`.

| Address | Swap | Behaviour |
|---|---|---|
| `09ED43C0` | `ForwardUnlessGateRejectsA09ED43C0` | Kind `0x23`, or `09F4D2B8(0x128B)` nonzero: returns `09ED319C(reference, second argument)`; otherwise 0. |
| `09EEAA80` | `ForwardUnlessGateRejectsB09EEAA80` | Same gate, forwarding to `09EE5ADC`. |
| `09EFAE44` | `ForwardUnlessSpecialOwnerCount09EFAE44` | Special-mode word other than `0x80`, or `09F4DB54(owner)` zero: returns `09EE5ADC(reference, second argument)`; otherwise 0. |
| `09ED8CD4` | `PhaseFollowAccepted09ED8CD4` | Phase 2, `09ED3010` nonzero, then whether `09ED3044(reference, second argument)` is nonzero. Otherwise 0. |
| `09EDA9F0` | `ForwardOrRejectByEffect09EDA9F0` | Slot named by the reference (bits 1..5 of byte `+2`) below 5 (signed), or `HasFieldCardEffect(owner, slot, 0x15D3)` nonzero: returns `09EDA614(reference, second argument)`; otherwise 2. |
| `09EDB030` | `OwnerQueryInSecondPhase09EDB030` | `09F4DB54(opponent of owner)` nonzero and phase 2: whether `09E9D5DC(owner)` is nonzero. Otherwise 0. |
| `09EE25B0` | `ListCountCompared09EE25B0` | `listed = 09F4DC3C(owner, table 09F67AD0)`; 0 when zero, else 0 when `09EB4918(reference)` is below `listed` (signed) and 2 otherwise. |
| `09EDD390` | `FollowNotAbovePairCount09EDD390` | `follow = 09ED2FA4(reference, owner)`; with `09F4F550(owner, 1)` nonzero and `follow` nonzero: whether the pair count is not below `follow` (signed). Otherwise 0. |
| `09EFA76C` | `SpecialModeCountdown09EFA76C` | Mode `0x80`: calls `09F2E210(reference, owner, slot)` and returns `0x7F`. Mode `0x7F`: calls `09F2FEBC(owner, 0x1F)` and returns 0. Otherwise 0. |
| `09EFAA2C` | `QueueByCountHalfword09EFAA2C` | Reference halfword `+0xC` equal to 2: calls `09F2A7EC(opponent, 2, 1)`; equal to 1: calls `09E9964C(opponent, 1, 1)`. Always returns 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_dispatch_steps/native_driver.cpp decomp/libduel_eng/reference_dispatch_steps.cpp -o /tmp/reference_dispatch_steps.so
python3 tools/test/tf1effects/reference_dispatch_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_dispatch_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit; every instruction offset of every
root is visited. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant
was detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
