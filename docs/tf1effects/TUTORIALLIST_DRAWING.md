# EU tutorial list: the draw function and the rest of its drawing routines

Source: `decomp/libtutoriallist/drawing.cpp` (EU ULES-00600 v1.01, `libtutoriallist` base `0x08EFCA00`, also loaded at
`0x08EEB400`; the code uses module-relative offsets). These are the last six functions of the module. Callees outside the
module are identified by import NID (`decomp/common/ehsys.h`); the sprite and text calls are named as in that header, and a
name here describes only what the routine's calls show. The screen state and its pages are described in
[TUTORIALLIST_SCREEN.md](TUTORIALLIST_SCREEN.md).

| Address | Swap | Behaviour |
|---|---|---|
| `08EFCCF4` | `Draw` | The module's per-frame draw function. List 0 clears the screen. Unless the phase is 4 (closing) or 0 (loading) it then builds list 4: sprite resource and title bar, tabs, the scroll bar (sized from the widths of the page's entries), up to 8 cells of entry rows from the scroll position, and the cursor frame; and list 5, which draws the fade. |
| `08EFD2F0` | `DrawTabs` | Draws the two page tabs (frame texture of key `0x1002`), each with its caption (string 2 + tab number of the table of key `0x1020`); the inactive tab is dimmed, clipped and gets an icon from the texture of key `0x1003`. The first tab takes half of the width, the second the rest. |
| `08EFD9F0` | `DrawEntryPanel` | Nine tiles of the texture of key `0x1003`: four 6x6 corners and the edges and middle stretched between them. |
| `08EFDC54` | `DrawCursorFrame` | Eight tiles whose corners move by one pixel with bit 3 of the first word of the graphics state (`FrameCounter`'s block), so the frame pulses. |
| `08EFDEE0` | `DrawFadingTile` | One 8x8 tile, first at full colour (when `solid`), then (when `enable`) again with an opacity that rises over the first half of every `period` frames and falls over the second. The opacity is computed in single-precision float. |
| `08EFE164` | `DrawScrollBar` | Track, a thumb of height max(10, track × visible / total) positioned by `position`, and two arrows drawn by `DrawFadingTile`. |

Scratch-register writes only reproduce residue the originals leave behind; they are not claimed to be observable by callers.

## What the oracle does not check, and what it cannot reach

* Floating-point registers are not compared by the oracle; `DrawFadingTile` is checked through its integer result, its call
  arguments (the opacity enters `SetColor`) and its memory effects.
* Instruction offsets that no input reaches, each with its argument:
  `DrawCursorFrame` `0xBC..0xC0` (the sign handling of a value that is 0 or 2);
  `DrawFadingTile` `0xF8..0x108`, `0x120..0x130`, `0x150..0x160`, `0x178..0x188` (conversions of values of 2^31 or more: the remainder
  is below half the period, the distance from the end is at most half the period plus one, and half the period is below 2^31),
  `0x1A4..0x1A8` (opacity below 0: a ratio of non-negative numbers) and `0x1F4..0x200` (opacity of 2^31 or more: at most 255);
  `Draw` `0x1B4..0x1BC` and `0x264..0x26C` (a position past the page's count inside loops that run below the count) and `0x340`
  (the copy of a branch-likely delay slot that nothing targets).
* `MAX` and `MIN` of `DrawScrollBar` are PSP instructions that the MIPS32 model rejects; the oracle now emulates them (signed
  comparison) when it meets them as a reserved-instruction exception.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/tutoriallist_drawing/native_driver.cpp decomp/libtutoriallist/drawing.cpp -o /tmp/tut_drawing.so
python3 tools/test/tf1effects/tutoriallist_drawing/native_differential.py --prx /private/local/libtutoriallist.prx --library /tmp/tut_drawing.so
```

Oracle: EU `libtutoriallist.prx` SHA256 `166c6bcbf5e26d2eae459714a9a6184e1abd16df1fdfd31f976347c931c07047`; original
instructions under Unicorn, random and edge-value registers and guest memory, two module bases, 8,192 comparisons per root;
every callee (import or module-local) is a controlled double, all general registers and HI/LO are compared at each callee
boundary and at exit together with the module data region and the stack. Repeated with undefined-behavior trap
instrumentation; a deliberately changed constant was detected. No runtime parity is claimed: the Windows session gate was not
run, and this module's draw function is not reached by the recorded replay sessions.
