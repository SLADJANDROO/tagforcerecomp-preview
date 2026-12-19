# EU zone-slot accessors and a card-id gate

Four EU `libduel_eng` leaves that call nothing. Three read from a (player, zone, index) slot reference; one
is a card-id membership gate. Base is `09E6B800`. Player records start at `09F79CEC` (stride `0xFAC`).

Slot reference resolution (shared by the first three): zones 11..15 index word-strided arrays inside the
player record (offsets `0x120`, `0x620`, `0x3A0`, `0x710`, `0xA80`, four bytes per index; player = low bit of
argument 0). Any other zone first adds the zone to the index (signed); an index below 11 is a field slot of the
player (stride 20 from record `+0x30`); otherwise the entry is one of the two target-override card entries
(`09F77E64` when argument 0 equals the word at `09F77DA0` **and** the zone equals the word at `09F77DBC`,
else `09F77E78`; the raw, unmasked argument 0 is compared).

| EU root | Offset | Bytes | Replacement | Behaviour |
| --- | --- | --- | --- | --- |
| 09F42FA8 | D77A8 | 424 | ZoneSlotCardId | low 13 bits of the slot's first halfword |
| 09F43150 | D7950 | 592 | ZoneSlotNineBitValue | `(bits 6..13 of the halfword at +2) * 2 + bit 13 of the halfword at +0` |
| 09F433A0 | D7BA0 | 208 | FieldSlotHalfword06 | zones 11..15: 0; otherwise the halfword at +6 of the field slot or override entry |
| 09E72150 | 6950 | 476 | CardIdListedGate | 1 for 32 listed card ids; for four further ids (`1645`, `185C`, `1522`, `1466`) 1 only when argument 1 is zero; otherwise 0 |

What the extracted fields mean is not established from these functions, so the replacements name only what
is read. The index is not bounds-checked by the originals; the test keeps indices inside mapped memory.
Registers the originals leave behind (r1 compare result, r3/r4 record products, HI/LO, the advanced index in r6)
are reproduced and compared.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/zone_slot_accessors/native_driver.cpp decomp/libduel_eng/zone_slot_accessors.cpp -o /tmp/zone_slot_accessors.so
python3 tools/test/tf1effects/zone_slot_accessors/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/zone_slot_accessors.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random registers and guest memory (records, override words and entries steered to both sides of each
comparison; zones 11..15, field indices and the override pair), two module bases, 8,192 comparisons per root;
registers (including HI/LO) and memory are compared at exit and every instruction offset of every root is visited.
The run was repeated with undefined-behavior trap instrumentation and a deliberate constant change was detected.
