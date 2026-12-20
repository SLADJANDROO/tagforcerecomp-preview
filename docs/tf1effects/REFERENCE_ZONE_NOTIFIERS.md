# EU packed-reference zone notifiers, kind test, table search and card-value dispatch

Source: `decomp/libduel_eng/reference_zone_notifiers.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten routines that take a packed card reference (card id halfword at +0, owner bit 0 of the byte at +2). Seven walk both
players and every zone of the monster row (five) or the whole field (eleven), test the reference against each zone with
`09EB4778(reference, player, zone)` and notify another step for the zones that pass. Callees are identified by address;
their game-level meaning is not claimed.

| Address | Swap | Behaviour |
|---|---|---|
| `09EEAAE4` | `NotifyMatchingZonesCode2_09EEAAE4` | Five monster zones: `09F2CCE4(reference, player, zone, card id, 2, 0)` for each match; returns 0. |
| `09EFE760` | `NotifyMatchingZonesCode3_09EFE760` | The same with code 3. |
| `09F0822C` | `NotifyMatchingZonesCode5_09F0822C` | The same with code 5. |
| `09EF8128` | `NotifyMatchingZonesCode5Owner_09EF8128` | Code 5 and the reference's owner bit as the last argument. |
| `09F617D8` | `CommandMatchingMonsterZones_09F617D8` | Five monster zones: `09F30A80(player, zone, 2, 0x1A90)` for each match. |
| `09F08BD0` | `NotifyMatchingFieldZonesWithTurn_09F08BD0` | Eleven zones, player = word at `111C60` xor the loop counter: `09F2E210(reference, player, zone)`. |
| `09EFE94C` | `NotifyMatchingFieldZonesWithKind_09EFE94C` | The same walk: `09F30770(player, zone, 1)`. |
| `09ED3044` | `ReferenceTestResult_09ED3044` | 1 when the six-bit field (bits 11..6 of the halfword at +2) is 0x23; otherwise whether `09ED2DCC(owner, 09EC72B8(), nine-bit field of the halfword at +4, 0, 0)` is nonzero. |
| `09E7C7F0` | `ReferenceInTableOrFallback_09E7C7F0` | Stores the reference at `10C384`; 1 when `09E7C420(reference, entry, 0)` is nonzero for any of the 0x101 eight-byte entries at module offset `FE1C0`; otherwise whether `09E881A4(reference)` is nonzero. |
| `09EE8094` | `ApplyCardValueToOpponent_09EE8094` | Value 1 (card 0x19D0: `09F54D0C(owner)`; 0x1744: 2; 0x11D8: 5); then `09F2A7EC(1 - owner, value, 1)`; returns 0. |

The walks keep the original's scratch registers (comparison flags, the delay-slot argument reload of the next
iteration); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_zone_notifiers/native_driver.cpp decomp/libduel_eng/reference_zone_notifiers.cpp -o /tmp/reference_zone_notifiers.so
python3 tools/test/tf1effects/reference_zone_notifiers/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_zone_notifiers.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double that clobbers the caller-saved registers (at most
30 entries, 60 for the eleven-zone walks, 300 for the table search), and guest memory is compared after every run
together with all registers and HI/LO at each callee boundary and at exit. The table search pairs the `lui` in a branch
delay slot with its use at the branch target. Repeated with undefined-behavior trap instrumentation; a deliberately
changed constant was detected. A Linux replay shows no regression; it does not reach these functions, and the Windows
gate has not been run.
