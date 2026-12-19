# EU reference predicates and small steps

Source: `decomp/libduel_eng/reference_predicate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small functions over packed card references (`packed_reference.h`), field slots, player records and a few state
words. Names describe verified data flow only; the game-level meaning of the callees is not claimed and they are
identified by address. "Side" is a player index (0/1).

| Address | Swap | Behaviour |
|---|---|---|
| `09F137E4` | `ModeStepForCards09F137E4` | Reference mode field (byte `+3` bits 4-5) equal to 1 and kind 5: returns 1. Card id `0x1694` or `0x1503`: returns `09F0FB30(reference)`. Otherwise 1. |
| `09EF8AB4` | `CountdownSpecialMode09EF8AB4` | Special-mode word `09F78788` equal to `0x7F`, or `0x80` (which first loads the count word `09F7878C` from the reference word at `+0x14`): when the count is nonzero calls `09F2A3FC(owner, 1)`, decrements the count and returns `0x7F`; otherwise 0. |
| `09F4DBB4` | `CountWithOverrideEntries09F4DBB4` | `09F4DB54(player)` plus one for each of the two target-override entries that names `player` and holds a nonzero card id, while overrides are enabled (`09F7BC44` bit 0). |
| `09EC310C` | `SlotCheckFails09EC310C` | Side must equal the reference owner and the slot be below 5 (signed) and occupied (card id bits nonzero); then 1 when `09F537D8(...)` returns 0. Otherwise 0. |
| `09EDDC40` | `ReferencedCardAccepted09EDDC40` | Kind `0x16`, flag bit 6 of byte `+0x15`, packed kind `0xE` at `+0x16`: looks up the id in the per-key halfword table at record base `+0x1F6C` (key = nine bits at `+0x14`) and returns whether `09F67950(id)` is nonzero. Otherwise 0. |
| `09EE1F20` | `KindFiveOwnerAccepted09EE1F20` | Kind other than 5: 1. Kind 5: 0 when `09F44114(owner, owner)` is 0, else whether the owner's record word at `+0x14` is nonzero. |
| `09E6D488` | `CardIdListedOrAccepted09E6D488` | 1 when `09F679C0(id)` is nonzero or the id is one of `19BD, 152E, 1476, 13E8, 1370, 133D, 1286`; else 0. |
| `09EBD1C0` | `SlotConfirmed09EBD1C0` | Slot below 5 (signed), slot halfword `+8` zero and `+6` nonzero; then whether `09F538AC(...)` is nonzero. Otherwise 0. |
| `09ED725C` | `SideAllowsWhenNoOtherCard09ED725C` | Side = owner xor reference flag (byte `+3` bit 6). Record word `+0x10` of that side zero: 0. Phase word zero: 1. Otherwise 1 when `CountOtherActiveFieldCardsWithId(opponent, 0x178B, -1)` is 0. |
| `09ED8F00` | `OwnerFollowPositive09ED8F00` | Owner's record word `+0x10` and the opponent's record word `+0xC` both nonzero, then 1 when `09ED2FA4(...)` is positive (signed); otherwise 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers. `09EF8AB4` returns `0x7F` on its
countdown path because the original sets `v0` after the call.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_predicate_steps/native_driver.cpp decomp/libduel_eng/reference_predicate_steps.cpp -o /tmp/reference_predicate_steps.so
python3 tools/test/tf1effects/reference_predicate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_predicate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit; every instruction offset of every
root is visited. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant
was detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
