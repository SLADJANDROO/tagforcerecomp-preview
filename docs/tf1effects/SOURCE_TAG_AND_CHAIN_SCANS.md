# EU card-id classifiers, chain-table scans and source-tag walks

Source: `decomp/libduel_eng/source_tag_and_chain_scans.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten routines that call no other function. Three classify a card id, two scan the field slots or the chain tables, and
five walk the effect lists hanging off field-card slots (or the two target overrides) by the packed source tag that
kind-6-and-up entries keep in their first halfword (low byte player, high byte zone; see `HasFieldZoneEffectFromSource`).
Names describe verified data flow only; unknown meanings stay neutral and are identified by address.

| Address | Swap | Behaviour |
|---|---|---|
| `09F4A608` | `FindFieldSlotByNineBitValue09F4A608` | Packed `(zone << 8) \| player` of the first occupied field slot (player 0 first, zones 0..10) whose nine-bit value equals the argument, or `0xFFFFFFFF`. |
| `09F4DA90` | `CountFieldCardsAndOverrides09F4DA90` | Occupied field zones of a player, plus one for each target override (when duel mode bit 0 is set) that names the player and carries a card. |
| `09F2449C` | `ReferenceInChainTables09F2449C` | 1 when a record of the tail chain table (signed count) or the chain records (unsigned count) holds the given owner bit, slot and nine-bit value. |
| `09F45194` | `RetagEffectSources09F45194` | Stores a new halfword in every kind-6-and-up effect entry of the occupied field slots whose first halfword equals the old tag. |
| `09F4590C` | `HasSourceTaggedEntry09F4590C` | Whether a slot's effect list holds an entry with this source tag whose kind is 10 or more, or 6/7 with bit 4 of the kind byte set. |
| `09F45C28` | `FindOverrideForSourceTag09F45C28` | The target overrides' effect lists (A first): the packed player/zone bytes of the override whose list has a kind-6-and-up entry with this tag, or `0xFFFF`. |
| `09F450D8` | `SetEffectEntryKind09F450D8` | Sets an entry's kind and value; kind 0 becomes kind 1 with cleared code and flags; an entry leaving kind 6-and-up for a plain kind takes the card id of the slot its tag names. |
| `09EABC4C` | `LookupCardIdAmount09EABC4C` | An amount for fourteen card ids, otherwise 0. |
| `09E8E568` | `ClassifyCardIdGroup09E8E568` | Group 1 for eleven card ids, 2 for three, 3 for one, otherwise 0. |
| `09E6F1E0` | `CardIdAllowedByFlags09E6F1E0` | 1 for ten ids; `flagA == 0` for four; `flagA == 0 && flagB != 0` for seven; otherwise 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/source_tag_and_chain_scans/native_driver.cpp decomp/libduel_eng/source_tag_and_chain_scans.cpp -o /tmp/source_tag_and_chain_scans.so
python3 tools/test/tf1effects/source_tag_and_chain_scans/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/source_tag_and_chain_scans.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory (field slots, effect lists linked by increasing indices, both
chain tables, the override state) steered to both sides of every branch, two module bases, 8,192 comparisons per root;
all registers, HI/LO and every supplied memory region are compared at exit. One instruction of `09E6F1E0` follows an
unconditional branch and is statically unreachable; it is reported as such. A `lui` in a branch delay slot of `09F45C28`
is paired with the load of its branch target. Repeated with undefined-behavior trap instrumentation (2,048 per root); a
deliberately changed constant was detected. A Linux replay shows no regression; it does not reach these functions, and
the Windows gate has not been run.
