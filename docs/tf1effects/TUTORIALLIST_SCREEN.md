# EU tutorial list: the screen's per-frame logic, pages, input and first drawing routines

Source: `decomp/libtutoriallist/screen.cpp` (EU ULES-00600 v1.01, `libtutoriallist` base `0x08EFCA00`, also loaded at
`0x08EEB400`; the code uses module-relative offsets). Callees outside the module are identified by import NID
(`decomp/common/ehsys.h`); their game-level meaning is claimed only where the name says so. The screen state is the
0xB8-byte `ListState` of `tutoriallist.h`: a phase, two pages of entries (entry numbers below 24), a window (scroll top and
cursor) and a width in cells for each entry.

| Address | Swap | Behaviour |
|---|---|---|
| `08EFCB54` | `Step` | Per frame. Phase 0 (load): once `TakeFinishedLoad` reports the file, `BuildPages`, fade in, phase 1. Phases 1 and 3: wait for the fade, then phase 2 or 4. Phase 2: `HandleInput`. Phase 4: `Shutdown`; returns 1 (left with a choice) or 2 (flag bit 4: left without one) once it finishes. Otherwise 0. |
| `08EFE570` | `TakeFinishedLoad` | While a load is in progress, nothing. With no finished load recorded it asks `StartFileLoad`; an already present buffer records one finished load. A recorded one is consumed and 1 is returned. |
| `08EFE708` | `ResolveKeyedResource` | Binary search of the key in the four-entry key table. A table found earlier is returned; otherwise, when `StartFileLoad` reports the file, the table is looked up by name (the entry's format with the language letter) and kept. |
| `08EFE43C` | `DrawNumber` | A positive number, right-aligned, one `DrawText` per digit from the last; the last digit's cell is x + 4 (one digit) or x + 8, each earlier digit 8 cells to the left. Zero or less draws nothing. |
| `08EFE894` | `FindKey` | Binary search of a halfword key in records of a given byte stride sorted by their first halfword; record number or -1. |
| `08EFE910` | `BuildPages` | Numbers the entries the game lists (`Unknown8b6ea5ec == 2`) into page 1 (entries below 8) or page 0, measures their names in cells of one text line, sets the empty slot's width to 1, shows the selected entry's page and scrolls it into view. |
| `08EFEBF8` | `HandleInput` | Cancel: leave without a choice. Confirm: choose the entry under the cursor. Up/down: move the cursor, scroll at the edges of the 8-cell window. Left/right/L/R/square: switch page. Each plays its sound; leaving fades out (phase 3). |
| `08EFD0E8` | `DrawSpriteResource1011` | Draws the sprite resource of key 0x1011 through the list passed in, then sets texture function, blend and GE state 4. Returns the list when the resource is missing. |
| `08EFD1A4` | `DrawTitleBar` | Draws three sprites from the texture of key 0x1003 and the title text (string 1 of the table of key 0x1020). |
| `08EFD824` | `DrawEntryRow` | Draws one entry's row: sprite, the panel (`08EFD9F0`, still original code in this change), the entry number and its name in a text box. |

Scratch-register writes only reproduce residue the originals leave behind; they are not claimed to be observable by callers.

## Instructions the oracle cannot reach

Three instruction groups are reported as unreachable rather than silently skipped, each with its argument:
`FindKey` offsets `0x2C..0x30` need `low + high` to overflow 32 bits (a table of more than 2^30 records);
`BuildPages` offsets `0x1E8..0x1EC` need `position + 1 >= count` right after `position < count - 1`, and `0x24C` needs a window
position at or beyond the page's count although the loop's own entry check `position < count - 1` holds;
`HandleInput` offsets `0x12C..0x130` (confirm on an unlisted position, which exits first), `0x2C8..0x2CC` and `0x348` are the same
two impossible cases. Where the C++ replicates such a path (for example the sign handling of `FindKey`) it follows the original
arithmetic.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/tutoriallist_screen/native_driver.cpp decomp/libtutoriallist/screen.cpp -o /tmp/tut_screen.so
python3 tools/test/tf1effects/tutoriallist_screen/native_differential.py --prx /private/local/libtutoriallist.prx --library /tmp/tut_screen.so
```

Oracle: EU `libtutoriallist.prx` SHA256 `166c6bcbf5e26d2eae459714a9a6184e1abd16df1fdfd31f976347c931c07047`; original
instructions under Unicorn, random and edge-value registers and guest memory steered to both sides of the branches (phases,
page flags, counts, widths, pad bits, key tables), two module bases, 8,192 comparisons per root; every callee (import or
module-local) is a controlled double, all registers and HI/LO are compared at each callee boundary and at exit together with the
module data region and the stack. Repeated with undefined-behavior trap instrumentation; a deliberately changed constant was
detected. No runtime parity is claimed: the Windows session gate was not run.
