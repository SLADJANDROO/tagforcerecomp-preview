# EU reference follow-up steps

Source: `decomp/libduel_eng/reference_followup_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small functions that run follow-up native steps for a packed reference or a pair of arguments. Names describe
verified data flow only; the game-level meaning of the steps is not claimed. Callees named in `duel_data.h`
(`HasFieldCardEffect`, `HasFieldCardEffectKind1Or2`) keep their names; the others are identified by address.
"Reference" means the packed card reference of `packed_reference.h` (card id, player/slot/kind halfword, value halfword).

| Address | Swap | Behaviour |
|---|---|---|
| `09E7E88C` | `ScoreOffsetFromTurnPlayer` | `s = 09F5A204()`; returns `2000 - s` when `arg0` is the turn player, else `s - 2000`. |
| `09E9D700` | `HasEitherFieldEffect16A1Or1502` | 1 when `HasFieldCardEffect(a0, 0x0B, 0x16A1)`; otherwise whether `HasFieldCardEffectKind1Or2(a0, 0x0B, 0x1502)`. |
| `09EDD31C` | `OwnerStepsSumNonzero09EDD31C` | When `09F43D74(owner)` is nonzero: `(owner record word +0x10) + 09ED2FA4(ref, owner) != 0`; else 0. |
| `09EE771C` | `Zone14EntryForSearchCode09EE771C` | `index = 09F54BF0(owner, 0x12E5)`; unless negative calls `09F2F408(ref, owner, &owner record zone-14 array[index])` (`+0x710`, stride 4). Returns 0. |
| `09EFF850` | `Zone14EntryForSearchValue09EFF850` | Same with `index = 09F4A7A0(owner, reference nine-bit value)`. |
| `09F0BCDC` | `ValueMatchesOrDelegates09F0BCDC` | For `a0 < 0x15` (signed): `a0 == (09F5A690(a1, a2) & 0xFFFF)`; otherwise `09F4ADF4(a1, a2, a0)`. |
| `09F0913C` | `QueueStepUnlessKindTwo09F0913C` | Kind 2 reference: returns `09EFF538()`. Otherwise `09F2BCEC(owner, card id, 0x11, nine-bit value)` and 0. |
| `09EBB02C` | `QueryWhenPrecheckIsOne09EBB02C` | Returns `09F538AC(a0, a1, a2) != 0` only when `09EB9FC8(a0, a1, ...)` returned exactly 1, else 0. |
| `09EFDC88` | `ForwardStepAfterModeQueue09EFDC88` | When the word at `09F78788` is `0x80`, first `09F2BCEC(owner, card id, 1, 0)`; then returns `09EE6F48(ref, a1)`. |
| `09F02A34` | `FollowUpWhenFieldEffectPresent09F02A34` | Reference with player byte (`+0x14`) and zone byte (`+0x15`): when `HasFieldCardEffect(player, zone, card id)` is nonzero calls `09F35970(ref, player, zone)`. Returns 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers. `09F0BCDC` and `09EFDC88` use the original's
signed comparison and branch structure unchanged.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_followup_steps/native_driver.cpp decomp/libduel_eng/reference_followup_steps.cpp -o /tmp/reference_followup_steps.so
python3 tools/test/tf1effects/reference_followup_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_followup_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch (turn player, reference
kind, special-mode word, record words, callee results zero/negative/exact), two module bases, 8,192 comparisons per
root; each native callee is a controlled double entered at most once, compared (all registers, HI/LO, memory) at the
boundary and at exit; every instruction offset of every root is visited. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected at the call boundary. Pointer-valued
inputs are kept inside mapped, aligned guest memory. A Linux replay shows no regression; it does not reach these
functions, and the Windows gate has not been run.
