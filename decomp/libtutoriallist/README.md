# `libtutoriallist`: the tutorial list screen

`libtutoriallist` is a small module (26 functions, loaded at `0x08EFCA00` and, for a second copy, at `0x08EEB400`) that
shows the game's list of tutorials. Another module calls `Start` once and a per-frame step until it reports it is done.
The module keeps its state in two blocks of its own data: a 0xB8-byte list state and a small set of resource handles
(heap, file buffer, load flags). Layouts and constants are in `tutoriallist.h`.

## Current C++ swaps

| File | Functions | Document |
|---|---|---|
| `lifecycle.cpp` | module entry, `Start`, `Shutdown`, selected-entry query, table preparation, file-buffer release/free, asynchronous file load start and completion, key comparison | [docs/tf1effects/TUTORIALLIST_LIFECYCLE.md](../../docs/tf1effects/TUTORIALLIST_LIFECYCLE.md) |
| `screen.cpp` | per-frame step, load polling, keyed lookups, page layout, pad handling, number/row/title drawing | [docs/tf1effects/TUTORIALLIST_SCREEN.md](../../docs/tf1effects/TUTORIALLIST_SCREEN.md) |
| `drawing.cpp` | the draw function, tabs, entry panel, cursor frame, fading tile and scroll bar | [docs/tf1effects/TUTORIALLIST_DRAWING.md](../../docs/tf1effects/TUTORIALLIST_DRAWING.md) |

All 26 functions of the module are covered.
