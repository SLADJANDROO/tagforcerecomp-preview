# EU live slot gates, forwards and flag gates

Source: `decomp/libduel_eng/live_slot_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten steps over a packed reference's field slot (`packed_reference.h`, `duel_data.h`). A slot is live while its stored
nine-bit value equals the reference's. Names describe verified data flow only; the game-level meaning of the callees is
not claimed and they are identified by address.

| Address | Swap | Behaviour |
|---|---|---|
| `09F5FC60` | `LiveSlotCommandZero09F5FC60` | Live slot with a nonzero `+8` halfword: `09F360C8(owner, slot, 0, 0)`. Returns 0. |
| `09F60D04` | `LiveSlotCommandPlain09F60D04` | Live slot with a nonzero `+8` halfword: `09F35E08(reference, owner, slot, nine-bit value)`. Returns 0. |
| `09F6171C` | `LiveSlotCommandKeyed09F6171C` | Live slot with a nonzero `+8` halfword: `09F30A80(owner, slot, 1, 0x1A90)`. Returns 0. |
| `09EF14D8` | `LiveSlotCardCommand09EF14D8` | Live slot with a nonzero `+8` halfword: `09F2CCB4(owner, slot, card id, 4, 1)`. Returns 0. |
| `09EF3DFC` | `DelayedCommandForLiveSlot09EF3DFC` | Flag bit (byte `+4` bit 2) clear, live slot and nonzero reference amount (`+8`): `09F28B88(reference, other owner, 500)`. Returns 0. |
| `09F0A380` | `KindFiveLiveSlotCommand09F0A380` | Kind 5 and live slot: `09F3592C(owner, slot, 0, 0)` and 0; kind 5 with a stale slot: 0. Any other kind returns `09EE56A0()`. |
| `09F10AC4` | `LiveSlotTableForward09F10AC4` | Stale slot: -1. Live slot: the owner's table word `[09F77888 + 4 * owner]` equal to 1 returns `09E7E988(reference, .., card id)`, otherwise `09F0FA40(reference)`. |
| `09F034C4` | `ChainAfterOwnerCommand09F034C4` | Sends `09F2BCEC(owner, card id, 1, 0)`. Then, with the flag bit clear, the owner record's halfword `+0x100` nonzero and halfword `+0xF8` holding card `0x175E`, returns `09EE54E4(reference, second)`; otherwise 0. |
| `09ED61F4` | `OpponentRankWithinBudget09ED61F4` | Opponent record word `+0xC` below 6, or `09ED2FA4(reference, owner)` of 3 or more: 0. Otherwise 1 when the owner's record word `+0x10` is at least `5 - 09ED2FA4(reference, owner)`, else 0. |
| `09F43FB8` | `PermissionFlagsGate09F43FB8` | Flags `09F43F00(index)`: bit 0 refuses; bit 1 refuses when `09F67950(card id at record-area halfword [4 * index + 0x1F6C])` is nonzero; bit 2 refuses an even index; bit 3 refuses an odd index; otherwise 1. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/live_slot_gate_steps/native_driver.cpp decomp/libduel_eng/live_slot_gate_steps.cpp -o /tmp/live_slot_gate_steps.so
python3 tools/test/tf1effects/live_slot_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/live_slot_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most twice, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay shows no regression; it
does not reach these functions, and the Windows gate has not been run.
