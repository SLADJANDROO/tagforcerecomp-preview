# EU short call chains: first-success checks, guarded forwards and a pending-record flush

Source: `decomp/libduel_eng/short_call_chains.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten routines that chain two or three native calls. Callees are identified by address; their game-level meaning is not
claimed.

| Address | Swap | Behaviour |
|---|---|---|
| `09EA7B3C` | `AnyCodeOrForward09EA7B3C` | 1 when `09F4C704(0x148E)` or `09F4C704(0x14DA)` is nonzero; otherwise `09EA7A04(a0, 0x1481)`. |
| `09EA88A4` | `ClearSlotUnlessChecked09EA88A4` | 1 when `09F465C0(a0, 0xB, 0x151E)` is zero; otherwise `09F28A68(a0, 0x151E)`, `09F2BCEC(a0, 0x151E, 5, 0)` and 0. |
| `09EB16D8` | `SetBothModes09EB16D8` | `09EB14F4()`, `09F4B900(word at 10C090, a0)`, `09F4B900(1 - word, a0)`, writes 2 to `111C78`, returns 1. |
| `09EDE1D0` | `ForwardIfEitherPlayerHasKind09EDE1D0` | `09EDC1BC(a0, a1)` when `09F4D838(0, 6)` or `09F4D838(1, 6)` is nonzero, else 0. |
| `09F49C40` | `CheckProbeOrForward09F49C40` | 1 when `09F465C0(0, 0xB, 0x1407)` or `09F4FAEC(a0, -1)` is nonzero; otherwise `09F67A40(a0)`. |
| `09F3CDFC` | `FlushPendingRecord09F3CDFC` | Passes the pending record at `10D0C0` (flag bit 15, low and high byte of the second halfword, third and fourth halfwords) to `09F450D8`, calls `09F62D88(0x24)` and clears the posted word `10D8CC`. |
| `09EEA380` | `ApplyConditionWhenTested09EEA380` | When `09F0E974(a0, 0, 0)` is nonzero, splits the halfword `09F0E8AC(a0, 0)` returns into two bytes for `09F2DCE4(a0, low, next, 0, 0)`; returns 0. |
| `09EDF570` | `AllThreeChecksPass09EDF570` | Whether `09ED30B8(a0)`, `09ED3010(a0, a1)` and `09EDD064(a0, a1)` are all nonzero. |
| `09EDB57C` | `ForwardWhenOwnerCountBelow09EDB57C` | `09ED3110(reference, a1)` unless `09F54018(owner)` is not below `09EC76B4(reference)` (signed), then 0. |
| `09EE0520` | `ForwardWhenReferenceTested09EE0520` | `09EE3264(reference, a1)` when `09ED2DF0(owner, 09EC763C(reference), nine-bit field of the halfword at +4, 0, 0)` is nonzero, else 0. |

`leaveResidue(...)` and the `upper(...)` writes only reproduce scratch registers the originals leave behind; they are
not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/short_call_chains/native_driver.cpp decomp/libduel_eng/short_call_chains.cpp -o /tmp/short_call_chains.so
python3 tools/test/tf1effects/short_call_chains/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/short_call_chains.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double that clobbers the caller-saved registers (at most
30 entries), and guest memory is compared after every run together with all registers and HI/LO at each callee boundary
and at exit. Repeated with undefined-behavior trap instrumentation; a deliberately changed constant was detected. A
Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
