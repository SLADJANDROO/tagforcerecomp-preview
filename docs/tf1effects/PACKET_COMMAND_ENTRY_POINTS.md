# EU packet-command entry points

Source: `decomp/libduel_eng/packet_command_entry_points.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Six wrappers that pack a command header and halfwords for the native action-packet queue `09F38F00`
(`EnqueuePacket`), plus one leaf predicate. Header: command number in the low byte, owner flag (`0x8000`) when the
owner argument is nonzero (exception: command 41 carries no owner flag).

| Address | Swap | Behaviour |
|---|---|---|
| `09F2FC0C` | `EnqueueCommand41` | Packs owner, two five-bit values, a ten-bit kind, a flag and two bytes into three halfwords. |
| `09F2F940` | `EnqueueCommand33SlotValue` | Command 33, mode `0x0E`, carrying the nine-bit value stored in the field slot at `arg1`. |
| `09F2FE5C` | `EnqueueCommand29Zone13` | Command 29, mode `0x0D`, carrying the nine-bit value of the first slot of the player's zone-13 array (record `+0x3A0`). |
| `09F289CC` | `EnqueueCommand2E` | Command 2E carrying the low 13 bits of the per-id halfword (records `+0x1F6C`, stride 4) selected by `arg2`, and `arg2`. |
| `09F2BD98` | `EnqueueCommand58` | Command 58, mode `0x0D`, only while the player record word at `+0x10` is nonzero; otherwise returns with `v0` untouched. |
| `09F2DBE0` | `EnqueueCommand35` | Command 35 (slot, `arg2`, constant 8), only while the card-id bits (`& 0x1FFF`) of the player's field slot `arg1` are nonzero; otherwise `v0` untouched. |
| `09F5BC74` | `SignedBiasIsPositive09F5BC74` | `0 < signed4bit(word 09F781D0 bits 15..18) + (flag 09F7D47C != 0 && table[turn] == 2)`. Neutral name: the meaning of the globals is unverified. |

Names stay descriptive of the verified data flow; the semantics of the commands themselves are not claimed.
Unknown record fields (`+0x10` word) are named by offset.

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers
(`v0`, `v1`, `a0..a3`, `t0`) the originals leave behind; they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/packet_command_entry_points/native_driver.cpp decomp/libduel_eng/packet_command_entry_points.cpp -o /tmp/packet_command_entry_points.so
python3 tools/test/tf1effects/packet_command_entry_points/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/packet_command_entry_points.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; the packet queue is a controlled double entered at most once, compared (all registers,
HI/LO, memory) at the boundary and at exit; every instruction offset of every root is visited. Repeated with
undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant was detected at the call
boundary. Pointer-valued arguments are kept inside mapped, aligned guest memory. A Linux replay shows no regression;
it does not reach these functions, and the Windows gate has not been run.

## Signed bias boundaries

The four bits at positions 15 through 18 encode values from −8 to 7.
Encoding 15 means −1 and still fails the strict positive test with a
bonus of one. Encoding zero succeeds only with the bonus. The state
table is read only if the global flag is set.
