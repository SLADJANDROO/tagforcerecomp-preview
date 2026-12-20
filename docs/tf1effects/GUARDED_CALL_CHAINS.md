# EU guarded call chains: flag and level checks, score threshold, mode dispatch and conditional notify

Source: `decomp/libduel_eng/guarded_call_chains.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten routines that guard a final native call (or their result) behind one or two earlier calls. "Owner" is bit 0 of the
byte at +2 of the packed reference. Callees are identified by address; their game-level meaning is not claimed.

| Address | Swap | Behaviour |
|---|---|---|
| `09ED9720` | `AllowedUnlessFlagged09ED9720` | 0 when `09F4C704(0x135D)` is nonzero or `09F43AB4(owner)` is zero; otherwise whether `09F465C0(owner, five-bit field, 0x152A)` is zero. |
| `09EE208C` | `ForwardUnlessBlocked09EE208C` | 0 when `09F4EE6C(owner)` or `09F4D2B0(owner, card id)` is nonzero; otherwise `09ED30B8(reference, a1)`. |
| `09E7E8D0` | `ScoreOrFixed09E7E8D0` | The value of `09F5A284()`; 0 when `09F24428(a0, 0x1A98, value)` is zero; 0x64 when `09E7E6E8(a0, a1)` is nonzero. |
| `09E8EBD0` | `ZoneScoredWithFlag09E8EBD0` | 1 when `09F4E3B0(a0, a1)` is nonzero, `09F55818(a0, a1) >= 5` (signed) and `09F54DD8(a0, 0x197F)` is nonzero. |
| `09E8ECD0` | `ZoneScoredWithCode09E8ECD0` | The same first two tests, then `09F4D3B4(a0, 0x1AA3, 3) > 0` (signed). |
| `09EA8088` | `NotifySlotUnlessChecked09EA8088` | 1 when `09F465C0(player, 0xB, 0x13F5)` is zero; otherwise `09EB5640(player << 31 \| 0x0A5013F5, 0, 0)`, `09F2CEC8(player, 0xB, 0x13F5, 0)` and 0. |
| `09E94098` | `DispatchOnModeValue09E94098` | 1 when bit 1 of the byte at `10D0BA` is set; otherwise `09F678F0(field of the word at 10D0A4)` selects `09E92F68()` (result 9) or `09E91FE8()`. |
| `09EE0EC0` | `ReferenceReadyResult09EE0EC0` | 0 when `09F4F01C(owner)` is negative or `09F24428(owner, card id, 09F0FB94(reference))` is zero; otherwise 2. |
| `09ECB830` | `NotifyThenForward09ECB830` | Unless the word at `10CF94` is nonzero: `09F2BCEC(owner, 0x16B8, 1, nine-bit field)` and `09EC7CA0(reference, a1)`; then returns `09ECE2C8(reference, a1)`. |
| `09ED9DA8` | `OwnerLevelAllowed09ED9DA8` | 1 when `09F43D74(owner)` is nonzero, `09F4E3B0(owner) >= 2` and `09F24428(owner, card id, 0) >= 2` (signed). |

Scratch-register writes only reproduce residue the originals leave behind; they are not claimed to be observable by
callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/guarded_call_chains/native_driver.cpp decomp/libduel_eng/guarded_call_chains.cpp -o /tmp/guarded_call_chains.so
python3 tools/test/tf1effects/guarded_call_chains/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/guarded_call_chains.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double that clobbers the caller-saved registers (at most
30 entries), and guest memory is compared after every run together with all registers and HI/LO at each callee boundary
and at exit. The two literal `lui` of `09EA8088` are declared literal; the `lui` in a branch delay slot of `09E94098`
is paired with its use. Repeated with undefined-behavior trap instrumentation; a deliberately changed constant was
detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
