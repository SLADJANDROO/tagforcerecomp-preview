# EU guarded step chains

Source: `decomp/libduel_eng/guarded_step_chains.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small functions that chain two native steps, guard one on a query, or classify a card id. Names describe verified
data flow only; the game-level meaning of the steps is not claimed. Callees already named in `duel_data.h` keep
their names (`ResolveCoordinate`, `CountActiveFieldCardsWithId`, `HasFieldCardEffect`, `CardFilter`).

| Address | Swap | Behaviour |
|---|---|---|
| `09F2B9A8` | `ResolveThenApplyKindD` | `coordinate = ResolveCoordinate(a0, 0x0D, a1)`, then `09F2B0E0(a0, 0x0D, a1, coordinate, a2)`; returns the second result. |
| `09F2BA04` | `ResolveThenApplyKindC` | Same with kind `0x0C`. |
| `09F4730C` | `CardIdClass09F4730C` | 1 for card ids `1A38, 1932, 1517, 12FD, 1300`, else 0. |
| `09F27520` | `SyncStepWhenTrackedActivityChanged` | Compares "a card with id `0x1510` is active" (`CountActiveFieldCardsWithId > 0`) with bit 2 of the target-override-enabled word `09F7BC44`; when they differ calls `09F2BE58(isActive)` and returns 1, else 0. |
| `09E8DBF4` | `FollowUpWhenCardFilterMatches` | When `CardFilter(a0, 0x15A3)` is nonzero returns `09E8DB14(a0, a1)`, else 0. |
| `09F2F040` | `RequestModeFourteenLastArgTwo` | Unless `a1` is negative: `coordinate = ResolveCoordinate(a0, 0x0B, a1)`, then `09F2E9CC(a0, coordinate, 0, 0x0E, 1, 2)`; returns that result (otherwise `v0` is left untouched). |
| `09F2F08C` | `RequestModeFourteenLastArgOne` | Same with last argument `1`. |
| `09F5D40C` | `QueueStepWhenQueryHolds09F5D40C` | For the reference at `a0` (owner = bit 0 of byte `+2`): when `09F28B88(a0, 1 - owner, 500)` is nonzero calls `09F2BCEC(0, card halfword, 1, 0)`. Returns 0. |
| `09F00B14` | `QueueStepUnlessFieldEffectPresent` | For the reference at `a0`: unless `HasFieldCardEffect(owner, 0x0B, card halfword)` is nonzero, calls `09F2BCEC(owner, card halfword, 5, turn number)`. Returns 0. |
| `09F60250` | `ApplyPackedFieldsTwice09F60250` | Reads the packed halfword/byte at `+0x14/+0x15` (value bits 0..8, flag bit 1, nibble bits 2..5 of the byte); calls `09F2FF90(flag, nibble, value)` then `09F35D34(object, flag, nibble)`. Returns 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/guarded_step_chains/native_driver.cpp decomp/libduel_eng/guarded_step_chains.cpp -o /tmp/guarded_step_chains.so
python3 tools/test/tf1effects/guarded_step_chains/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/guarded_step_chains.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch (listed card ids,
callee results zero/nonzero, negative arguments), two module bases, 8,192 comparisons per root; each native callee is a
controlled double entered at most once, compared (all registers, HI/LO, memory) at the boundary and at exit; every
instruction offset of every root is visited. Repeated with undefined-behavior trap instrumentation (2,048 per root);
a deliberately changed constant was detected at the call boundary. Pointer-valued inputs are kept inside mapped,
aligned guest memory. A Linux replay shows no regression; it does not reach these functions, and the Windows gate
has not been run.
