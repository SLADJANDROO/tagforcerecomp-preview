# EU card-id classifiers

Seven EU `libduel_eng` functions are pure compare ladders: they take a card id, walk a fixed list of
id constants in a fixed order and return a small class value for the first match, or 0. They touch no
memory besides (for three of them) one halfword read, and call nothing. The replacements keep the lists
as ordered constant tables (no id appears twice, so order cannot change the result) and share one lookup.

| EU root | Offset | Bytes | Replacement | Id source | Ids | Class values |
| --- | --- | --- | --- | --- | --- | --- |
| 09EC72B8 | 5BAB8 | 900 | CardIdClass09EC72B8 | halfword at arg 0 (r3 ends as the matched constant, else 4856) | 70 | 1×66, 2×3, 5×1 |
| 09F49084 | DD884 | 488 | CardIdClass09F49084 | argument 0 | 36 | 0×8, 1×22, 2×4, 3×2 |
| 09E6E9F4 | 31F4 | 368 | CardIdClass09E6E9F4 | argument 0 | 29 | 1×29 |
| 09E6E8B4 | 30B4 | 320 | CardIdClass09E6E8B4 | argument 0 | 25 | 1×25 |
| 09F482D8 | DCAD8 | 300 | CardIdClass09F482D8 | halfword at arg 0 (r3 ends as the id) | 21 | 1×5, 2×9, 3×7 |
| 09F4926C | DDA6C | 284 | CardIdClass09F4926C | argument 0 | 22 | 1×22 |
| 09EC76B4 | 5BEB4 | 168 | CardIdClass09EC76B4 | halfword at arg 0 (r3 ends as the id) | 10 | 1×2, 2×3, 3×4, 10×1 |

Values are listed as `value×count`. What the classes mean is not established from these functions alone
(the callers decide), so the replacements are named by address.

Return values: r2 carries the class. The variants that read the id from memory leave it zero-extended in r3
(09EC72B8 leaves the constant register in r3, which is the matched id, or the last constant compared, 4856, when
nothing matches). Variants taking the id directly compare all 32 bits of argument 0.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/card_id_classifiers/native_driver.cpp decomp/libduel_eng/card_id_classifiers.cpp -o /tmp/card_id_classifiers.so
python3 tools/test/tf1effects/card_id_classifiers/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/card_id_classifiers.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn with random live registers and surrounding memory, every 16-bit id at two module bases, plus random and
boundary 32-bit values for the raw-argument variants; registers (including HI/LO) and memory are compared at exit and
all instruction offsets of every root are visited. The test was repeated with undefined-behavior trap instrumentation
and a deliberately altered table entry was detected.
