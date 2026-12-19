# EU override-pair gate (09E9DFCC)

One 340-byte EU `libduel_eng` leaf (no calls). Base is `09E6B800`; player records start at `09F79CEC`
(stride `0xFAC`), field slots at record `+0x30` (stride 20). It reads the two target-override entries
(A: player `09F77DA0`, zone `09F77DBC`; B: player `09F77DA4`, zone `09F77DC0`).

Result 1 unless every check passes, in this order:

1. A: the nine-bit value of A's field slot (`(bits 6..13 of the halfword at +2) * 2 + bit 5 of the byte at +1`)
   equals the word at `09F77E8C`.
2. The two-bit selector (bits 5..6) of byte `+1` of entry `[09F77E8C]` in the per-id byte array that follows the two player
   records (`record base + 0x1F6C`, stride 4) equals the word at `09F77E90`.
3. A nonzero word at `09F77DA8` ends the check with 0.
4. B: the same two tests against B's slot, using the per-zone words at `09F77E94 + 4 * zone` and
   `09F77EA8 + 4 * zone`; both holding gives 0.

What the words mean is not established from this function alone, so they are named by address and the
replacement is named after what it compares. The original does not bound-check zones or the expected-id words; the
test keeps them in mapped memory. Scratch registers it leaves behind (r2..r7, HI/LO) are reproduced.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/override_pair_gate/native_driver.cpp decomp/libduel_eng/override_pair_gate.cpp -o /tmp/override_pair_gate.so
python3 tools/test/tf1effects/override_pair_gate/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/override_pair_gate.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random registers and guest memory with every comparison met and missed in turn, two module bases, 8,192
comparisons; registers (including HI/LO) and memory compared at exit; all 85 instruction offsets visited. The run was
repeated with undefined-behavior trap instrumentation and a deliberately changed array offset was detected.
