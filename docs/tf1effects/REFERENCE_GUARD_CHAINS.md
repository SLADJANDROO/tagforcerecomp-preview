# EU reference guard chains: level checks, field decoders, a per-player scan and a flag-pair setter

Source: `decomp/libduel_eng/reference_guard_chains.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten routines that guard a packed reference through two or three native tests. "Owner" is bit 0 of the byte at +2 of the
reference; "nine-bit field" is bits 14..22 of the halfword at +4. Callees are identified by address; their game-level
meaning is not claimed.

| Address | Swap | Behaviour |
|---|---|---|
| `09ED7114` | `LevelForKind09ED7114` | Kind (bits 11..6 of the halfword at +2) 0x23: 0 when `09ED2F9C(reference, owner) < 2` (signed), else 2 when `09F43D74(owner)` is nonzero and 0 otherwise; any other kind: `09ED30B8(reference, a1)`. |
| `09EDA868` | `ForwardWhenAllowed09EDA868` | 0 unless `09F44114(owner, owner)` is nonzero and `09F24428(owner, card id, 0) >= 2`; then `09ED30B8(reference, a1)`. |
| `09EDB8D8` | `TypeFieldIsAll09EDB8D8` | 0 unless bits 5..4 of the byte at +3 are 2; then whether byte 1 of `09F4A214(...)` is 0xF, tried on the high and the low halfword of the word at +0x14 (each `>> 3`). |
| `09EDBE60` | `SlotFreeAndAllowed09EDBE60` | 0 when `09F4670C(owner, 0xB, 0x16B8, field)` is nonzero or `09F44114(owner, owner)` is zero; otherwise whether `09F24428(owner, card id, 0) >= 2`. |
| `09EDCA00` | `AnyPlayerQualifies09EDCA00` | 1 when for player 0 or 1 `09ED2F9C(reference, player)`, `09F43D74(player)` and `09F24428(player, card id, 0)` are all nonzero. |
| `09EDD50C` | `ScoreCountAccepted09EDD50C` | 0 unless `09ED5870()`; with `n = 09F52058(10C5A0 word, 10C5BC word)`: 1 when `n >= 2`, 0 when `n = 0`, and for 1 whether `09F52524(words, 1) == 1`. |
| `09EE0CB4` | `ForwardWhenTested09EE0CB4` | 0 unless `09ED2DCC(owner, 1, field, 0, 1)` and `09ED3010(reference, a1)` are nonzero; then `09ED3110(reference, a1)`. |
| `09ED6AC0` | `FieldScoreNonNegative09ED6AC0` | 0 when `09F469D0(field, card id)` is nonzero or `09ED30B8(reference, a1)` is zero; otherwise whether `09F4A7A0(owner, field) >= 0`. |
| `09F63638` | `SetFlagPair09F63638` | When `09F67188(7)` is nonzero and the byte at `base + 09F67278() + 0x120` is zero, sets it and the byte at `base + 09F674A0() + 0x3C + 0x1EC` to 1 and returns 1; otherwise 0. |
| `09EDBF88` | `AnyIndexAllowed09EDBF88` | 1 when `09F24428(owner, card id, i)` is nonzero for any `i` below the count at offset 0xC of the owner's player record (`10E4EC + 0xFAC * owner`). |

Scratch-register writes only reproduce residue the originals leave behind; they are not claimed to be observable by
callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_guard_chains/native_driver.cpp decomp/libduel_eng/reference_guard_chains.cpp -o /tmp/reference_guard_chains.so
python3 tools/test/tf1effects/reference_guard_chains/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_guard_chains.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double that clobbers the caller-saved registers (at most
30 entries; the offset lookups of `09F63638` return small values so the written bytes stay mapped), and guest memory is
compared after every run together with all registers and HI/LO at each callee boundary and at exit. Repeated with
undefined-behavior trap instrumentation; a deliberately changed constant was detected. A Linux replay shows no
regression; it does not reach these functions, and the Windows gate has not been run.
