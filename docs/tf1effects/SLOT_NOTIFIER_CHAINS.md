# EU slot notifier chains: lookups that notify, forward or loop over native calls

Source: `decomp/libduel_eng/slot_notifier_chains.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten routines built from a slot or flag lookup followed by notifying, forwarding or repeated native calls. "Owner" is bit
0 and "field" the five-bit field at bits 1..5 of the byte at +2 of a packed reference. Callees are identified by address;
their game-level meaning is not claimed.

| Address | Swap | Behaviour |
|---|---|---|
| `09EAA930` | `NotifyIfSlotKnownA09EAA930` | 1 when `09F46898(player, 0xB, 0x140C)` is negative; otherwise `09F2CEC8(player, 0xB, 0x140C, 0)`, `09EB5640(player << 31 \| 0x0450140C, 0, value)` and 0. |
| `09EAA9AC` | `NotifyIfSlotKnownB09EAA9AC` | The same with `09F4694C`, `09F2CFDC(.., value)` and code `0x1A02`. |
| `09F02244` | `ApplyReferenceSlot09F02244` | `09F46898(owner, field, card id)`, `09F3592C(owner, field, 0, 0)`, and when the first result is not negative `09F28B88(reference, result, 3000)`; returns 0. |
| `09F14A48` | `ForwardUnlessOwnerUnready09F14A48` | -1 when `09F4F01C(owner)` is -1 or `09EB4918(reference)` is zero; otherwise `09F0FB30(reference, a1)`. |
| `09F25A84` | `RepeatNotifyByLookup09F25A84` | With `n = 09F4C704(0x132C)` positive: `09F28A10(-1, 0x132C)` then `09F28AE8(a0, 0x1F4)` n times; the result is the last call's. |
| `09F3A5C8` | `ClearEffectEnableBit09F3A5C8` | With bit 0 of the mode flags (`110444`) set, `09F447E4(word, 0x19B8, 1, 1)` for the card words at `10E602` and `10F5AE`; always clears the bit, calls `09F44DC8(old flags)` and clears the posted word `10D8CC`. |
| `09EF70D8` | `DispatchOnState09EF70D8` | State word `10CF88`: 0x7F stores the halfword `111D1C` at reference + 8, `09EB481C()`, `09F358C0(reference, result)`, returns 0; 0x80 calls `09E998C4(owner, field)` and returns 0x7F; else 0. |
| `09EA8C5C` | `RefreshSlotFromRecord09EA8C5C` | When `09F467F0(player, 0xB, 0x143D)` is nonzero, `09F28A68(player, 0x143D)` and `09F28AB0(player, (record word + 5) / 10)` using the player's record at `10E4EC + 0xFAC * (player & 1)`; returns 1. |
| `09EDF340` | `ReferenceThreeStage09EDF340` | 2 when `09F43D74(owner)`, `09F4E708(owner, owner, field)` and `09F24428(owner, card id, 0)` are all nonzero, else 0. |
| `09F41668` | `TogglePendingState09F41668` | Saves the halfword `10D0C2` to `110450`; when `10D8D0` is zero sets it to 1 and calls `09F62D88(6)`; otherwise, if `09F62DD0(6)` is zero, calls `09F62D88(0x24)` and clears `10D8CC`. |

Scratch-register writes only reproduce residue the originals leave behind; they are not claimed to be observable by
callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/slot_notifier_chains/native_driver.cpp decomp/libduel_eng/slot_notifier_chains.cpp -o /tmp/slot_notifier_chains.so
python3 tools/test/tf1effects/slot_notifier_chains/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/slot_notifier_chains.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double that clobbers the caller-saved registers (at most
30 entries; the lookup of `09F25A84` returns small counts), and guest memory is compared after every run together with
all registers and HI/LO at each callee boundary and at exit. The literal `lui` of the two slot notifiers are declared.
Repeated with undefined-behavior trap instrumentation; a deliberately changed constant was detected. A Linux replay
shows no regression; it does not reach these functions, and the Windows gate has not been run.
