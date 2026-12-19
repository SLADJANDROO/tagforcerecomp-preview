# Ten request-record and request-state functions

Complete primary functions from the exact-ID inventory: the request-record recorder (`09E99404`), two resets, an arming
step, two identical-body commit steps, a flag-update caller, a range step and two small predicates. They touch the global
request record at `09F7D500` and a block of duel request state starting at `09F7D4BC`. Field names describe the observed
operations. The gameplay meaning of the selector and the units of the range remain unresolved. Base is `09E6B800`; plain `libduel_eng` swaps relocate calls and data
for every module copy.

## Reading the state changes

The two reset entries differ even if both select 9. Passing 9 to the ordinary reset clears
`+0x34`. The dedicated reset selects 9 and saves its argument at `+0x34`. Both copy
`kLocalPlayer` from `duel_data.h` into `+0x1C`. The copy records the player at reset time.

A nonzero selector allows the arming step to consume it and set the pending flag at
`+0x0C`. The range step passes `+0x20` and the unsigned 32-bit sum of `+0x24` and
`+0x28` to the callback. It clears the flag after the callback returns. These observations
describe individual entry points and do not establish a mandatory call order.

## EU entry points

| EU root | Offset | Bytes | Replacement | Behaviour |
| --- | --- | --- | --- | --- |
| 09E99404 | 2DC04 | 36 | StoreRequestRecord | stores (arg0, arg1, low16(arg2), low16(arg3)) in the request record and jumps to the next native step |
| 09E9C6C8 | 30EC8 | 52 | ResetRequestStateWithArgument | state word 04 = arg0; words 34, 10, 0C cleared; word 1C = the local player at `09F77884` |
| 09E9C734 | 30F34 | 56 | ResetRequestStateForSelectorNine | state word 04 = 9; word 34 = arg0; words 10, 0C cleared; word 1C = local player |
| 09E9CDC0 | 315C0 | 56 | ArmRequestStateThirteen | when word 04 is nonzero: clear it, set word 0C = 1 and word 14 = 13 |
| 09E9D010 | 31810 | 56 | CommitRequestStateA | word 20 = arg0, word 00 = arg2, then the shared commit with (1, 1, 0); returns 1 |
| 09E9D048 | 31848 | 56 | CommitRequestStateB | identical body at a second address |
| 09E9B200 | 2FA00 | 32 | UpdateRequestFlagsReturnZero | runs the shared flag update and returns 0 |
| 09E9B47C | 2FC7C | 60 | ApplyRequestRange | applies (word 20, word 24 + word 28) through the shared step, then clears word 0C |
| 09E9A2A4 | 2EAA4 | 48 | RecordMismatchAtEleven | 2048 when arg0 differs from the record's first word and arg1 is 11, else 0 |
| 09EE7D08 | 7C508 | 56 | ContextOwnerMatchAtEleven | 2048 when arg0 equals bit 0 of byte 2 of the object behind the pointer at `09F7866C` and arg1 is 11, else 0 |

State word numbers are byte offsets from `09F7D4BC`. The return site after every non-tail call and the scratch registers
the originals leave are reproduced.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/request_state_leaves/native_driver.cpp decomp/libduel_eng/request_state_leaves.cpp -o /tmp/request_state_leaves.so
python3 tools/test/tf1effects/request_state_leaves/native_differential.py \
  --prx /private/local/libduel_eng.prx --library /tmp/request_state_leaves.so
```

The oracle requires the EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91` and runs the
original instructions under Unicorn with random registers (plus edge values in the argument lanes) and random guest
memory in which the fields read are varied, at two module bases. Native callees are controlled doubles that check what
they receive, require the expected number of calls and return random registers; the full register state (including
HI/LO) and all listed memory are compared at every boundary and at exit. Each root runs 4,096 comparisons (2,048 per
base) with all instruction offsets visited; the run was repeated with undefined-behavior trap instrumentation (1,024
per root) and a deliberate constant change was detected.

## Limits

The callees are controlled doubles. Effectful swaps declare no purity or regions, so `TF_DECOMP_VERIFY` does not check
them per call. The official Windows session gate was not run; replay reach is reported on the pull request.
