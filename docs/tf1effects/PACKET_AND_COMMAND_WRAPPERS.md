# Ten packet and command-49 wrappers

Complete primary functions from the exact-ID inventory. Each is a short EU body that packs a command header
(or a selector) and up to three halfwords and jumps (tail call) to a shared native step, so that step's result
and registers are the wrapper's own. Base is `09E6B800`; plain `libduel_eng` swaps relocate calls for every module copy.
Command numbers are protocol values with no gameplay interpretation. The header takes bit 15 from "owner word is
nonzero" (not from its low bit) and leaves the unmasked header in r2.

Packet queue wrappers (callee `09F38F00`, EnqueueNativeActionPacket, already merged):

| EU root | Offset | Bytes | Replacement | Packet (header, h1, h2, h3) |
| --- | --- | --- | --- | --- |
| 09F28A68 | BD268 | 36 | EnqueueCommand2F | (0x2F+owner, low16(arg1), 1, 0) |
| 09F2AF2C | BF72C | 36 | EnqueueCommand33 | (0x33+owner, 13, low16(arg2), low16(arg1)) |
| 09F2F984 | C4184 | 44 | EnqueueCommand3F | (0x3F, (arg1 & 0x3FF) << 6 \| bit \| 0x1E, bit \| 0x5C, 0), bit = arg0 & 1 |
| 09F2FDF0 | C45F0 | 36 | EnqueueCommand29A | (0x29+owner, low16(arg1), 0, 0) |
| 09F2FE14 | C4614 | 36 | EnqueueCommand29B | identical body at a second address |
| 09F3068C | C4E8C | 48 | EnqueueCommand3A | (0x3A+owner, (arg1 & 0xFF) \| 0x100, low16(arg2), high16(arg2)) |
| 09F622B4 | F6AB4 | 8 | ForwardToEnqueuePacket | unchanged jump to 09F38F00 |
| 09F622BC | F6ABC | 8 | ForwardToPacketEndpoint | unchanged jump to the neighbouring entry 09F38FD8 |

Command-49 publisher wrappers (callee `09F62D88`, added to `host_command49_wrappers.cpp`):

| EU root | Offset | Bytes | Replacement | Words |
| --- | --- | --- | --- | --- |
| 09EB1348 | 45B48 | 56 | PublishCommand49Selector10 | selector 10, word0 = arg0, word1 = low16(arg1) \| (((arg2 & 0xF) \| 0x10) \| (arg3 & 0xFF) << 8) << 16; r2/r3 keep the two parts |
| 09EB13E8 | 45BE8 | 20 | PublishCommand49Selector13 | selector 13, arguments 0 and 1 unchanged |

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/packet_and_command_wrappers/native_driver.cpp \
  decomp/libduel_eng/enqueue_packet_wrappers.cpp decomp/libduel_eng/host_command49_wrappers.cpp -o /tmp/pkt.so
python3 tools/test/tf1effects/packet_and_command_wrappers/native_differential.py \
  --prx /private/local/libduel_eng.prx --library /tmp/pkt.so
```

The oracle requires the EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91` and runs
the original instructions under Unicorn with random registers (plus edge values in the argument lanes) at two module
bases. The callee is a controlled double that checks the four words it receives, requires exactly one call, and
returns random registers; the full register state and memory are compared at that boundary and at exit. Each root
runs 4,096 comparisons (2,048 per base) with all instruction offsets visited; the run was repeated with
undefined-behavior trap instrumentation (1,024 per root). A deliberate change of one command number was detected.

## Limits

The callees are controlled doubles. Effectful swaps declare no purity or regions. The official Windows session gate was
not run; replay reach is reported on the pull request.

## Comparing the two selector 10 entries

Both publish command 49 with argument 0 unchanged as the first payload word.
The second word differs only in the second nibble of its upper half.

| Bits | 09EB1348 | 09EB1380 |
| --- | --- | --- |
| 31..24 | low byte of arg3 | low byte of arg3 |
| 23..20 | 1 | low nibble of arg4 |
| 19..16 | low nibble of arg2 | low nibble of arg2 |
| 15..0 | low half of arg1 | low half of arg1 |

For arg1 = `0x1234`, arg2 = `0xB`, arg3 = `0xCD` and arg4 = `0xA`, the words are
`0xCD1B1234` and `0xCDAB1234` respectively. The publisher sees the low half in r2
and the shifted upper half in r3. Selectors 6 and 9 expose those pieces in reverse order.
See `command49.h` and [the second entry](CLOSING_SMALL_STEPS.md).
