# EU keyed state gates

Source: `decomp/libduel_eng/keyed_state_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten gates that look a card or slot up (a keyed flag lookup `09F4D2B0`, a per-slot table entry or a record word of the
opposing owner) and then answer, forward or notify. Packed references follow `packed_reference.h` (owner = bit 0 of byte
`+2`, kind = halfword `+2` bits 6..11). Names describe verified data flow only; the game-level meaning of the callees,
keys and record words is not claimed and they are identified by address or offset.

| Address | Swap | Behaviour |
|---|---|---|
| `09EDD590` | `ForwardForRatedOrTableFlag09EDD590` | Opposing owner's record word `+0xC` nonzero and (`09F465C0(owner, 0xB, 0x1846)` nonzero or table word `09F77DC4` nonzero): returns `09EDC98C(reference, second)`; otherwise 0. |
| `09EB2B98` | `CardIdForSlotEntry09EB2B98` | Entry `index` of the table at `09F790DC`: 0 when slot mode `09F790E0` is `0x4A`, or when it is 4, the entry's bit 5 flag of byte `+0x11` equals the held word `09F77884` xor 1 and `09F43470(flag, 0xF)` is zero. Otherwise the 13-bit card id of the halfword `+0x10`. |
| `09EE1AA4` | `CallWhenKindFieldsMatch09EE1AA4` | Kind `0x16`, byte `+0x15` bit 1 equal to the owner, bits 2..5 below 5, bit 7 set and byte `+0x16` bits 3..6 equal to `0xE`: returns `09ED6480(reference)`; otherwise 0. |
| `09ECB204` | `ApplySlotWordAndNotify09ECB204` | Stores the low halfword of the owner's slot word for the reference's kind bits (byte `+2` bits 1..5) at halfword `+8`, calls `09F2C388(owner, kind bits, 4, 0)` and `09F30664(owner, kind bits, 0)`. Returns 1. |
| `09EDBAB0` | `FlagLookupForKeyedCard09EDBAB0` | `09ED30B8()` zero: 0. Kind `0x23`: 1. Otherwise key by card (0x169E: 0x1532, 0x167E: 0x129E, 0x15B6: 0x157F, any other: the caller's saved register) and whether `09F4D2B0(owner, key)` is nonzero. |
| `09EDD140` | `FlagThenRatingForKeyedCard09EDD140` | Kind `0x23`: 1. Otherwise key by card (0x17F6: 0xFF8, 0x175B: 0xFA7, any other: the caller's saved register): `09F4D2B0(owner, key)` zero gives 0, else 1 unless `09F465C0(owner, 0xB, key)` is nonzero. |
| `09EDA360` | `StateCodeForOpposingWord09EDA360` | Kind other than `0x23` needs `09F4D2B0(owner, 0x159D)` nonzero (else 0). Then 1 when the opposing owner's record word `+0xC` is nonzero, otherwise whether `09F55BBC()` is nonzero. |
| `09EDDCCC` | `CountedStateForOwner09EDDCCC` | Kind `0xF`, byte `+0x16` bit 5 equal to the owner and halfword `+0x14` of `0xBB8` or more (signed): whether `09F44114(owner, 0)` and then `09F44114(owner, 1)` are both nonzero. Otherwise 0. |
| `09F0A9CC` | `SpecialModeScheduleOrNotify09F0A9CC` | Special-mode word (`09F78788`) `0x7F`: `09F28B88(reference, opponent, 100 * sum of the halfwords 09F7D51C/1E/20)`, returns 0. Word `0x80`: `09E998D4(owner, kind bits, 3)`, returns `0x7F`. Otherwise 0. |
| `09F153C8` | `CounterGateForKind509F153C8` | Kind other than 5: 1. Counter word `09F78798` at 1: `09F0E80C(reference, owner, 0xE, halfword 09F7D51E)`, returns 1. At 0: `09E99824(opponent, halfword +0, 0)`, counter incremented, returns 0. Other values: 1. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/keyed_state_gate_steps/native_driver.cpp decomp/libduel_eng/keyed_state_gate_steps.cpp -o /tmp/keyed_state_gate_steps.so
python3 tools/test/tf1effects/keyed_state_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/keyed_state_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most twice, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay shows no regression; it
does not reach these functions, and the Windows gate has not been run.
