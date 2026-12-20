# EU small call forwarders, list pruners and a reference classifier

Source: `decomp/libduel_eng/small_call_forwarders.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten routines built around one or two native calls, plus one leaf. Callees are identified by address; their game-level
meaning is not claimed. Effect lists are the 16-bit-index lists of 8-byte entries used by `card_slots.cpp`.

| Address | Swap | Behaviour |
|---|---|---|
| `09E6EC40` | `ChainedStepPair09E6EC40` | `09E6EC80(a, b, 09E6EB94(a, b))`; returns the second result. |
| `09EB47D8` | `ForwardRecordWord09EB47D8` | `record = 09EB4574(key)`; -1 without a record or when its word at `+8` is zero, otherwise `09EB4870(key, that word)`. |
| `09E726F0` | `AcceptedByEitherTest09E726F0` | 1 when `09F55A98(a, b & 0xFFFF)` is nonzero, otherwise whether `09F4D840(a, b)` is nonzero. |
| `09E99428` | `PublishCopiedState09E99428` | Stores `a` and `b` in two published words, copies `2 * min(count, 8)` bytes from `source` into the published buffer with `09F62E50` and calls `09E99344()`. |
| `09F4160C` | `FlushPendingRecord09F4160C` | Passes the four halfwords of the pending record at `10D0C0` to `09F43844` (the first as a flag from its top bit), calls `09F62D88(0x24)` and clears the word at `10D8CC`. |
| `09F44B90` | `RemoveKindThreeEntries09F44B90` | Removes (`09F442E0`) every kind-3 entry of the effect list whose head is the halfword at `11045A + 4 * index`; each next link is read first. |
| `09F44874` | `RemoveEntriesExceptKeepCode09F44874` | Removes every entry of a slot's effect list except plain-kind entries (below 6) with code `0x164F`. |
| `09E88090` | `AnyTableEntryAccepts09E88090` | 1 when `09E87760(value, entry)` accepts one of the 182 eight-byte entries at `FEE60` (first accepted wins), otherwise 0. |
| `09F0BE28` | `FillResultTable09F0BE28` | For each index below `min(count, 5)` (signed count at `10D080`) stores `09F0BD90(word at 10D078, index)` in the result table at `10C9E0 + 0x6B0`. |
| `09EB5D24` | `ReferenceAllowed09EB5D24` | 0 for a reference of kind `0x22`; for card `0x1282` 0 only for kind 2; for card `0x1A7A` and ten listed ids 0 when bits 4..5 of the byte at `+3` equal 2; otherwise 1. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/small_call_forwarders/native_driver.cpp decomp/libduel_eng/small_call_forwarders.cpp -o /tmp/small_call_forwarders.so
python3 tools/test/tf1effects/small_call_forwarders/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/small_call_forwarders.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double that clobbers the caller-saved registers (at most
eight entries, 200 for the table loop), and guest memory is compared after every run together with all registers and
HI/LO at each callee boundary and at exit. A `lui` in a branch delay slot of three routines is paired with the use at
its branch target. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed
constant was detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has
not been run.
