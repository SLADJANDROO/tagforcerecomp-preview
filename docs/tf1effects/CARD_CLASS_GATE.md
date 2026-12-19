# EU card class gate (09E6EF5C)

One 332-byte EU `libduel_eng` function. Arguments: `(first, slot, secondFlag, ...)`. The card id is the low 13 bits
of the halfword at `records + 0x1F6C + 4 * slot` (the per-id table after the two player records at `09F79CEC`).
Base is `09E6B800`.

Result:

* 3 for any of the card ids 6959, 6958, 6534, 6533, 5929, 5925, 5868, 5000, 4999, 4998;
* otherwise 0 when the result of `09F55818(first, slot, secondFlag, ...)` is below 5 (signed);
* otherwise the flags step `09E8EDF4(first, slot, 2, 0)` is masked with 16 (`secondFlag` zero) or 64 (nonzero):
  nonzero gives 1 for card id 0x1864 and 0 for any other id; zero gives 1 when the first result is below 7, else 2.

What the two steps compute is not established from this function, so the replacement is named by address.

## Readability and residue

`cardClassGate` states the behaviour; `leaveResidue(...)` only reproduces scratch registers (MIPS names `at`, `v0`,
`a0..a3`, `s0..s4`) the original leaves behind. Those registers are not claimed to be observable by any caller.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/card_class_gate/native_driver.cpp decomp/libduel_eng/card_class_gate.cpp -o /tmp/card_class_gate.so
python3 tools/test/tf1effects/card_class_gate/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/card_class_gate.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random registers and guest memory with the card id, the first step's result (below/above 5 and 7) and the flags
step's result steered to both sides of every comparison, two module bases, 8,192 comparisons; both callees are
controlled doubles entered at most once, compared (registers, HI/LO, memory) at the boundary and at exit; all 83
instruction offsets visited. The run was repeated with undefined-behavior trap instrumentation and a deliberately
changed card id was detected.
