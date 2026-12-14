# BOOT (ehsys, the engine library)

`BOOT` is the game's resident module: the engine every other Module calls (`libehsys_*`, the `NID`s in [ehsys.h](../common/ehsys.h)). The translator
makes 2,108 functions of it (`BOOT_f_<address>` in the generated code; counting secondary entries, 2291 hook points). The work goes area by area, one
pull request per batch; [PROGRESS.md](PROGRESS.md) lists every function and its status (rebuild it with `python tools/decomp/boot_progress.py
<install>/gen/BOOT.c`; per-function notes go in [progress.tsv](progress.tsv)). Method and rules: [docs/DECOMP.md](../../docs/DECOMP.md).

| Area | Files | Functions |
|---|---|---|
| Window drawing, layout and input | [window.cpp](window.cpp), [window_content.cpp](window_content.cpp), [window_layout.cpp](window_layout.cpp), [window_update.cpp](window_update.cpp) | 26 |
| C library: memory, byte texts, 16-bit texts, random numbers, search | [clib.cpp](clib.cpp), [clib.h](clib.h) | 33 |
| Arithmetic: 64-bit integers, software `double` and float conversions | [softfloat.cpp](softfloat.cpp), [softfloat.h](softfloat.h) | 27 |
| C library: numbers from text (`strtol` family), the big numbers behind printing and reading doubles | [numtext.cpp](numtext.cpp), [numtext.h](numtext.h) | 27 |
| Graphics list setters: one piece of drawing state, a draw or a copy as graphics-chip commands | [gu.cpp](gu.cpp), [gu.h](gu.h) | 57 |
| Graphics library: the functions taking a context, its start-up, chip callbacks, debug screen settings | [gu_context.cpp](gu_context.cpp), [gu.h](gu.h) | 24 |
| Graphics library: setters on the current context, buffers, on/off states, callbacks, pause/resume | [gu_state.cpp](gu_state.cpp), [gu.h](gu.h) | 26 |
| Graphics library: frame steps: buffers and their swap, sending and calling lists, ending objects, waiting for a signal | [gu_frame.cpp](gu_frame.cpp), [gu.h](gu.h) | 9 |
| Small one-line functions from across the engine: fixed answers, empty steps, one field read or stored | [small.cpp](small.cpp), [small.h](small.h) | 25 |
| Wrappers that pass the call on to another function (sound, music, movies, files, models, packs, network), and a few engine settings | [wrappers.cpp](wrappers.cpp), [small.h](small.h) | 40 |
| Engine settings: one word read or stored at a fixed address, engine block addresses, short steps that pass the call on | [settings.cpp](settings.cpp), [small.h](small.h) | 45 |
| Sound commands for fixed sound groups, network settings, small decimal-number helpers, the draw clear values, comparisons | [steps11.cpp](steps11.cpp), [small.h](small.h) | 40 |
| Short steps on movie, card, module and sound objects, vector setters, hooks swapped and settings cleared | [fields.cpp](fields.cpp), [small.h](small.h) | 38 |
| Vector and colour setters, file helpers, the font object's settings, sound and network resets | [objects.cpp](objects.cpp), [small.h](small.h) | 27 |
| Small stack-frame wrappers: save data parts, C library steps, movie, sound and network steps | [frames.cpp](frames.cpp), [small.h](small.h) | 36 |
| Lookups: card level and attribute tests, font flags, save data fields, sound entries, movie queue peeks | [lookups.cpp](lookups.cpp), [small.h](small.h) | 35 |
| Bit fields of card data, settings and sound entries; own network record; graphics slot marks | [fields2.cpp](fields2.cpp), [small.h](small.h) | 23 |
| Small steps: save data parts and copies, vectors, drawing and script tables, font, movie reset, sound mute | [steps.cpp](steps.cpp), [small.h](small.h) | 35 |
| Short call chains: card tables, save data entries, sound cues, network record and sound heap setters | [chains.cpp](chains.cpp), [small.h](small.h) | 35 |
| More call chains: save item bits, deck slot halfwords, C library wrappers, movie status bits, random step, clears | [chains2.cpp](chains2.cpp), [small.h](small.h) | 36 |
| Third call chain set: save item marks, settings bits, card texts and table entries, sound slots and cues, small checks | [chains3.cpp](chains3.cpp), [small.h](small.h) | 36 |
| Fourth call chain set: settings bits, card number checks, effect set-up, movie queue, matrices, sound helpers | [chains4.cpp](chains4.cpp), [small.h](small.h) | 38 |
| Fifth call chain set: font flag bits and sizes, module step pairs, 3x3 matrices, text matches, C library streams | [chains5.cpp](chains5.cpp), [small.h](small.h) | 35 |
| Sixth call chain set: card record fields and checks, graphics table loads, sound voices and levels, movie queue peeks | [chains6.cpp](chains6.cpp), [small.h](small.h) | 29 |
| Seventh call chain set: one-word GPU commands, the sound random step, a movie queue push, save data helpers, list and slot helpers, drawing chains | [chains7.cpp](chains7.cpp), [small.h](small.h) | 29 |
| Eighth call chain set: GPU command words, save data slots, card table reads and checks, a 16-slot ring, handler and sound job helpers | [chains8.cpp](chains8.cpp), [small.h](small.h) | 31 |
| Ninth call chain set: two-word GPU commands, sound object and slot lookups, save entries and flags, panel and text drawing chains | [chains9.cpp](chains9.cpp), [small.h](small.h) | 19 |
| Tenth call chain set: a random range, save data scans, stream and thread setup, a panel chain, an identity matrix check, a pair table lookup | [chains10.cpp](chains10.cpp), [small.h](small.h) | 9 |
| Eleventh call chain set: save entry writers and defaults, system call wrappers that note the error code, a sound cue start, a draw block reservation, card texts, an event transform | [chains11.cpp](chains11.cpp), [small.h](small.h) | 9 |
| Twelfth call chain set: a record queue, graphics commands 0xD8-0xDA and 0xC0, sound cue volumes, a system call wrapper, entry flag writers, C library calls that set up their thread first, a pair pick | [chains12.cpp](chains12.cpp), [small.h](small.h) | 11 |
| Thirteenth call chain set: a font layout call, save entries, an address graphics command, two kind 5 event steps, system call wrappers that keep the error code, a module record check | [chains13.cpp](chains13.cpp), [small.h](small.h) | 12 |
| Fourteenth call chain set: a full-screen colour fill, a file header size, a sound level, an object check, a sound object attach, a four-word graphics command, two stream calls | [chains14.cpp](chains14.cpp), [small.h](small.h) | 8 |
| Fifteenth call chain set: a frame match counter, a panel request, a capped save value, a scaled sound step, a pool block, a file name's dot, a font line width, a 16-bit text reader | [chains15.cpp](chains15.cpp), [small.h](small.h) | 8 |
| Sixteenth call chain set: a handle pass-on, free sound slots, a sound entry's address, a sound player state, a panel's last value, a frame slot check, the steps on entering a scene, a sound group start | [chains16.cpp](chains16.cpp), [small.h](small.h) | 8 |
| Seventeenth call chain set: two effect commands, reading and resetting a file header's size, random capital letters, a save entry flag, finding a sound by its id | [chains17.cpp](chains17.cpp), [small.h](small.h) | 7 |
| Eighteenth call chain set: two packed graphics commands, a screen mode check, a file table search, swapping a stream limit, writing a 16-bit text character | [chains18.cpp](chains18.cpp), [small.h](small.h) | 6 |
| Nineteenth call chain set: three six-card checks, removing an item from a linked list, adding to a capped save value, a kind 5 effect run, a card's save word address | [chains19.cpp](chains19.cpp), [small.h](small.h) | 7 |
| Twentieth call chain set: a six-card check, a sound cue's remaining length, an 8-bit text reader, an effect handle, a card pick mark, a raw stream write, a music channel release | [chains20.cpp](chains20.cpp), [small.h](small.h) | 7 |
| Twenty-first call chain set: pushing a script thread record, reading a movie chunk, a card icon check, copying profile texts, counting text lines, sorting values, a growing sum | [chains21.cpp](chains21.cpp), [small.h](small.h) | 7 |
| Twenty-second call chain set: a 0xC9 graphics command, retrying a sound start, a card id from its code, a value hook, a sound record by id | [chains22.cpp](chains22.cpp), [small.h](small.h) | 5 |
| Twenty-third call chain set: making a sound id, drawing a label by kind, seeking a movie frame, swapping two blocks, resetting card flags, a record field address, a sound range index | [chains23.cpp](chains23.cpp), [small.h](small.h) | 7 |
| Twenty-fourth call chain set: graphics commands 0x54 to 0x57, finding a rank, setting a table slot, finding an address in a list, drawing a scaled rectangle, a count tier, a sorted search | [chains24.cpp](chains24.cpp), [small.h](small.h) | 7 |
| Twenty-fifth call chain set: giving sound channels to a record, a sound's state flags, composing a 4x4 matrix, refreshing the peer list, copying a directory entry's name | [chains25.cpp](chains25.cpp), [small.h](small.h) | 5 |
| Twenty-sixth call chain set: draining the command list, setting a scroll position, starting a card pick, stopping sounds by range, unlinking a movie chunk | [chains26.cpp](chains26.cpp), [small.h](small.h) | 5 |
| Twenty-seventh call chain set: submitting an audio buffer, opening a card pick, resetting a voice slot, a fixed list check, opening a file with a fixed extension | [chains27.cpp](chains27.cpp), [small.h](small.h) | 5 |
| Twenty-eighth call chain set: running a screen effect, stepping a stream chunk, finding a pick entry, binding a texture file, sending a command mode | [chains28.cpp](chains28.cpp), [small.h](small.h) | 5 |
| Twenty-ninth call chain set: a held-button repeat tick, a number as 16-bit text, a fixed set of cards, setting up the module table, setting a screen effect | [chains29.cpp](chains29.cpp), [small.h](small.h) | 5 |
| Thirtieth call chain set: counting down peer timeouts, two more fixed card sets, a lookup by byte key, an on/off message handler | [chains30.cpp](chains30.cpp), [small.h](small.h) | 5 |
| Thirty-first call chain set: a signed number as 16-bit text, a texture area, reading whole sectors, a shadow strength from a colour, opening a movie in the game's language | [chains31.cpp](chains31.cpp), [small.h](small.h) | 5 |
| Thirty-second call chain set: a second localized movie open, a number read from 16-bit text, registering a file key, an identity matrix check | [chains32.cpp](chains32.cpp), [small.h](small.h) | 4 |
| Thirty-third call chain set: adding a value to a small list, a handler chosen by name, an entry's size, starting a movie's buffer | [chains33.cpp](chains33.cpp), [small.h](small.h) | 4 |
| Thirty-fourth call chain set: finding a chunk of one of two kinds, filling in a command header (two variants), checking a peer name | [chains34.cpp](chains34.cpp), [small.h](small.h) | 4 |
| Thirty-fifth call chain set: resetting a table of 768 slots, a pair of capped counters, printing to a file through a 1 KB buffer | [chains35.cpp](chains35.cpp), [small.h](small.h) | 3 |
| Thirty-sixth call chain set: three graphics chip command builders (a jump over reserved list space, an address command, a fixed text drawing setup) | [chains36.cpp](chains36.cpp), [small.h](small.h) | 3 |
| Thirty-seventh call chain set: a best-fit block search, one of three 16-bit values from a table entry, stepping a ring of queued items | [chains37.cpp](chains37.cpp), [small.h](small.h) | 3 |
| Thirty-eighth call chain set: a heap's used and free totals, setting a level on an "EHF" object, closing an entry by id | [chains38.cpp](chains38.cpp), [small.h](small.h) | 3 |
| Thirty-ninth call chain set: formatted text drawn in a box (two forms), adding experience with level-ups | [chains39.cpp](chains39.cpp), [small.h](small.h) | 3 |
| Fortieth call chain set: a fixed set of nine card ids, copying graphics vertices with an offset, copying a table of nine records | [chains40.cpp](chains40.cpp), [small.h](small.h) | 3 |
| Forty-first call chain set: two more fixed sets of nine card ids, a scene pass started only for kind 5 | [chains41.cpp](chains41.cpp), [small.h](small.h) | 3 |
| Forty-second call chain set: another fixed set of nine card ids, removing an entry from a list of 260-byte entries, a two-mode setup on a handle | [chains42.cpp](chains42.cpp), [small.h](small.h) | 3 |
| Forty-third call chain set: three values of a table entry, freeing four held blocks back to their pool | [chains43.cpp](chains43.cpp), [small.h](small.h) | 2 |
| Forty-fourth call chain set: a small request for kinds 1, 2 and 5, two values scaled from 0..58 to 0..10 and passed on | [chains44.cpp](chains44.cpp), [small.h](small.h) | 2 |
| Forty-fifth call chain set: an entry's data inside a pack file, posting a network entry's message | [chains45.cpp](chains45.cpp), [small.h](small.h) | 2 |
| Forty-sixth call chain set: a binary search in a fixed table of 111 keyed entries, setting the drawing scissor and region | [chains46.cpp](chains46.cpp), [small.h](small.h) | 2 |
| Forty-seventh call chain set: whether a character is an upper-case or a lower-case letter | [chains47.cpp](chains47.cpp), [small.h](small.h) | 2 |
| Forty-eighth call chain set: finishing a text box, the start-up of the game's systems | [chains48.cpp](chains48.cpp), [small.h](small.h) | 2 |
| Forty-ninth call chain set: removing a network entry, a binary search in a fixed table of 101 entries keyed by 16-bit codes | [chains49.cpp](chains49.cpp), [small.h](small.h) | 2 |
| Fiftieth call chain set: building a two-part panel on the current layer, drawing a text line at a given position | [chains50.cpp](chains50.cpp), [small.h](small.h) | 2 |
| Fifty-first call chain set: a request that only runs for kind 5, a binary search in a sorted table of ids | [chains51.cpp](chains51.cpp), [small.h](small.h) | 2 |
| Fifty-second call chain set: drawing a two-part count badge, resetting the screen state block | [chains52.cpp](chains52.cpp), [small.h](small.h) | 2 |
| Fifty-third call chain set: reading one of four flags from a record, a check for ten fixed card ids | [chains53.cpp](chains53.cpp), [small.h](small.h) | 2 |
| Fifty-fourth call chain set: two more checks for fixed lists of ten card ids | [chains54.cpp](chains54.cpp), [small.h](small.h) | 2 |
| Fifty-fifth call chain set: one more fixed card id list, a node's horizontal span clipped to the screen | [chains55.cpp](chains55.cpp), [small.h](small.h) | 2 |
| Fifty-sixth call chain set: sending a network entry's message with a 16-bit tag | [chains56.cpp](chains56.cpp), [small.h](small.h) | 1 |
| Fifty-seventh call chain set: freeing open streams' buffers, a deck recipe's name in the game's language | [chains57.cpp](chains57.cpp), [small.h](small.h) | 2 |
| Fifty-eighth call chain set: writing a number as 16-bit text | [chains58.cpp](chains58.cpp), [small.h](small.h) | 1 |
| Fifty-ninth call chain set: running a step into a fresh display list and sending it | [chains59.cpp](chains59.cpp), [small.h](small.h) | 2 |
| Sixtieth call chain set: a third display list run, the growth progress from the system save | [chains60.cpp](chains60.cpp), [small.h](small.h) | 2 |
| Sixty-first call chain set: a fourth display list run, taking an entry out of a ring list by id | [chains61.cpp](chains61.cpp), [small.h](small.h) | 2 |
| Sixty-second call chain set: a fifth display list run, a duelist's short value from the game state | [chains62.cpp](chains62.cpp), [small.h](small.h) | 2 |

## Window drawing ([window.cpp](window.cpp), [window_content.cpp](window_content.cpp), [window.h](window.h), [boot.h](boot.h))

A window block (`WindowBlock`, 0x120 bytes; `libtitle::Window` is the same memory seen from the title code) holds up to 16 window items and the
set's own style. `DrawWindowContent` (`EF9B5D06`) is what a screen calls each frame to draw the set.

| Function | Swap | What it does |
|---|---|---|
| `FUN_08848a14` (`EF9B5D06`) | `BOOT.DrawWindowContent` | the whole set: the frames of its windows, then the content: the grid of cells (background, selection highlight, per-cell callback, overlay), the scroll arrows and the dialog buttons; fades everything by rewriting the alpha of the colour commands while the set opens or closes |
| `FUN_088418b8` (`14BFFB01`) | `BOOT.DrawWindows` | lays out and draws the frame of every window item, lowest priority first |
| `FUN_08842808` | `BOOT.DrawWindowItem` | one window: the frame (a mesh of 16-bit sprites bound to the block's frame sheet, optional overlay mesh), the body text and the title text |
| `FUN_08841b8c` (`8AC7E9E7`) | `BOOT.WindowTextBottom` | the y the cells start at: just below the window's body text |
| `FUN_08843984`, `FUN_0884a1fc` | `BOOT.FindWindowItem`, `BOOT.WindowAnimationStep` | find the item of a style; how far a window's open / close animation is |
| `FUN_08849f44` (`646197AD`), `FUN_08849e40` (`40D6B29D`), `FUN_08849fb8` | `BOOT.DrawCellBackground`, `BOOT.DrawSelectedCell`, `BOOT.DrawBoxSprites` | a cell's blue background, the orange pulsing highlight of the selected cell, and the nine-piece box both use |
| `FUN_0884a4a0` (`91E5BB91`), `FUN_08849b0c` (`B7DFD65E`) | `BOOT.DrawScrollArrow`, `BOOT.DrawWindowButton` | a blinking scroll arrow; a dialog button with its label |
| `39ADDA9F` (`FUN_088493cc`) | `BOOT.UpdateWindow` ([window_update.cpp](window_update.cpp)) | one frame of a window set's input and state: opening, reading the pad (move the selection among cells or dialog buttons, confirm, cancel), the answer animation, closing; answers -1 nothing, -2 cancelled, else the chosen cell or button |
| `FUN_0884a2c8`, `FUN_0884a3d0`, `5B4DADF5`, `0190A327` | `BOOT.SelectPreviousCell`, `SelectNextCell`, `MoveSelectionBack`, `MoveSelectionOn` | the selection one cell back or on (wrapping or not, skipping cells that cannot be chosen) |
| `B0F320E6`, `FA53F08C`, `F60A4259`, `8171F765` | `BOOT.BeginClose`, `StartItemClosing`, `ItemSettled`, `ConfirmCancelMask` | start closing a window; whether its item has finished appearing or disappearing; the pad masks of confirm and cancel |
| `FUN_08843aa0` and the VFPU helpers `0881d3d8`, `0881d5c0`, `0881d334` | `BOOT.FadeColour` | the colour `factor` of the way between two colours, through floats (so a byte b comes back as b - 1: the engine's own rounding); the animations use it to halve the alpha. Checked against the generated code on 100000 random colours and factors: no difference |
| `FUN_0884368c` | `BOOT.PlaceRect` | the corners of a rectangle for one of seven anchors |
| `FUN_08841e9c` | `BOOT.LayoutWindowItem` ([window_layout.cpp](window_layout.cpp)) | one frame of an item's layout: the item's phase (new, opening, shown, closing, closed), the size worked out from the text when the style changed, the five-step open / close animation (texts hidden and half-faded, the window grown from or shrunk to half its height, a ghost overlay) and the frame mesh |
| `FUN_08842c68`, `FUN_088435b4`, `FUN_08843808`, `FUN_088439cc` | `BOOT.BuildFrameMesh`, `BOOT.FrameVertexCount`, `StyleDiffers` | the frame mesh: eight border pieces, the filler column in rows of eight pixels, the tail and the title strip, as sprites (two vertices each) in the display list's data; how many vertices it needs; whether a style changed |

Natives call each other directly, so only the entry points above show as "first call" in the log; `tools/decomp/decomp_compare_skip.sh BOOT ...` compares captures
with all of them on and off.

PC style: `DrawWindowItem` asks `pcStyleWindow` ([pc_style.h](../common/pc_style.h), implemented in `libtitle/panels.cpp`) to draw a glass panel over the
frame's rectangle instead of the frame's sprites; it declines (and the game's frame is drawn) unless the PC style is on and libtitle is on a screen
whose sheet has the pieces (the options / card list screens, which include Free Duel).

The window drawing, layout and input paths of BOOT are all decompiled. The text and GU wrappers in [ehsys.h](../common/ehsys.h) are named but still generated code.
Debt: `boot::WindowBlock` and `libtitle::Window` describe the same memory; the title code should move to the former.

## C library ([clib.cpp](clib.cpp), [clib.h](clib.h))

The game was linked with a C library (newlib) for its memory blocks and texts, plus its own helpers for the 16-bit texts that card names
and messages use. These are leaf functions called from everywhere, many times per frame; the swaps work on guest memory directly.

| Address | Swap | What it does |
|---|---|---|
| `0880A5B4`, `0880CDFC` | `Abs`, `IsSpace` | `abs`; `isspace` through the library's character-class table (`kCharClasses`) |
| `0880A694` | `BinarySearch` | `bsearch` with a game compare function |
| `0880CDD4` | `CurrentLibraryState` | the C library state of the running thread (`k0`'s block), else the shared one (`kDefaultLibraryState`) |
| `0880DB70`, `0880DA9C`, `0880DB10` | `ReadMultiByteChar`, `...WithState`, `...Restartable` | `mbtowc` / `mbrtowc`: one-byte characters only |
| `0880DBB0`, `0880DC98` | `FindByte`, `CompareMemory` | `memchr`, `memcmp` |
| `0880DD1C`, `0880DE40`, `0880E140` | `CopyMemory`, `MoveMemory`, `FillMemory` | `memcpy` (in 16-byte, then 4-byte chunks when aligned, which decides overlapping copies), `memmove`, `memset` |
| `0880FF70`, `0880FFA8` | `SeedRandom`, `Random` | `srand` / `rand`: a 64-bit generator in the library state (+168) |
| `08810FD0`, `08811218`, `08811258`, `0881133C` | `CompareTextIgnoringCase`, `CompareText`, `CompareTextResult`, `CompareTextUpTo` | `strcasecmp`, `strcmp` (and its last step, a separate piece of code), `strncmp` |
| `0881106C`, `0881128C`, `08811458`, `08811324` | `AppendText`, `CopyText`, `CopyTextUpTo`, `TextLength` | `strcat`, `strcpy`, `strncpy`, `strlen` |
| `08811118`, `088115E0`, `08811648` | `FindChar`, `FindLastChar`, `FindText` | `strchr`, `strrchr`, `strstr` |
| `088409AC` .. `08840B3C` | `CompareWideText`, `WideTextLength`, `WideCharIndex`, `CopyWideText(UpTo)`, `AppendWideText(UpTo)`, `ReverseWideText` | the same for 16-bit texts; `WideCharIndex` answers a position (-1 when absent), `ReverseWideText` its length |

Quirks kept: `memmove` answers the END of the destination when it copied backwards (overlap with the destination after the source);
`strcasecmp` compares bytes as signed while looping and unsigned in its answer; `strrchr` tests the whole register for "character 0".

Checked: the replay `sessao_20261213_124536` (title to Free Duel, 3,800 frames) gives 15 identical captures with these swaps on and skipped
(`TF_DECOMP_SKIP`), and `TF_DECOMP_VERIFY` finds no difference; 20 of the 33 run there. All 33 were also called directly (460 calls with
edge cases: unaligned and overlapping blocks, empty texts, bytes above 0x7F, counts 0..100) from a test-only plugin under
`TF_DECOMP_VERIFY`, with no difference. `BinarySearch` calls back into the game, so verify does not run it twice; the replay covers it.

## Arithmetic ([softfloat.cpp](softfloat.cpp), [softfloat.h](softfloat.h))

The PSP's processor does `float` maths in hardware but has no `double` unit and no 64-bit divide, so the compiler turned those
operations into calls to a small library (GCC's "fp-bit" software floating point and its 64-bit helpers). A double is taken apart
into kind / sign / exponent / fraction (`DoubleParts`, `FloatParts`), worked on, then put together with round-to-nearest-even.

| Address | Swap | What it does |
|---|---|---|
| `08816C3C`, `08816C64`, `088171D8` | `Multiply64`, `Divide64`, `Remainder64` | 64-bit `*`, unsigned `/` and `%` (dividing by zero stops the game, as the original's built-in check does) |
| `088178B4`, `08817920`, `08817784`, `08817978` | `UnpackFloat`, `UnpackFloatStoreKind`, `PackFloat`, `MakeFloat` | a float taken apart / put together |
| `08817C5C`, `088179F4`, `08818DB8` | `UnpackDouble`, `PackDouble`, `MakeDouble` | the same for doubles (rounding and denormals happen in `PackDouble`) |
| `08817D70`, `08818730` | `AddDoubleParts`, `CompareDoubleParts` | add and compare on taken-apart numbers |
| `088180B8`, `08818120`, `08818194`, `0881850C` | `AddDouble`, `SubtractDouble`, `MultiplyDouble`, `DivideDouble` | `+ - * /` for doubles |
| `08818894` .. `08818B3C` | `DoubleEqual`, `DoubleNotEqual`, `DoubleGreater`, `DoubleGreaterOrEqual`, `DoubleLess`, `DoubleLessOrEqual` | comparisons: a three-way answer; for a NaN each answers the value that makes its test false |
| `08818BC4`, `08818CA0`, `088179A8`, `08818DEC`, `08818D74` | `IntToDouble`, `DoubleToInt`, `FloatToDouble`, `DoubleToFloat`, `NegateDouble` | conversions and `-a` |

Written step by step like the original rather than with the PC's own `double` maths, because the results differ in corners:
multiply and divide round twice when the answer is a denormal, NaNs keep this library's conventions (a float NaN's "quiet" bit is
bit 20, a NaN result of `*` takes the product's sign, `inf - inf` and `0 * inf` give the library's own NaN at `088721B0`), and
`DoubleToInt` answers the largest int of the right sign for values out of range.

Checked: in the replay only the 64-bit integer functions run (captures identical with the swaps on and skipped, verify clean).
All 27 were called directly from a test-only plugin under `TF_DECOMP_VERIFY` (which now also compares r3 and f0 for these):
about 76,000 calls with random numbers, ±0, infinities, NaNs, denormals, values near overflow and short mantissas that make exact
ties, with no difference. A deliberately wrong build was caught on every call. Dividing by zero stops at the same `break` with
the swap and the original.

## Numbers and text ([numtext.cpp](numtext.cpp), [numtext.h](numtext.h))

Reading a whole number out of text, and the "big number" helpers the C library uses to turn a double into its exact decimal digits
and back. A `BigNumber` is a whole number of any size stored as 32-bit words, lowest first; spare ones are kept in 16 free lists in
the library state (+76, by size class), and the powers 5^4, 5^8, ... are made once and kept there too (+72).

| Address | Swap | What it does |
|---|---|---|
| `0880BF10` | `ErrorCodeAddress` | where `errno` is (the first word of the library state) |
| `08812784`, `08812948` | `TextToLongWithState`, `TextToLong` | `strtol`: spaces, sign, `0x`, digits in base 2..36 while they fit; too big gives the largest value and `errno` = 34 |
| `08812C68`, `08812E14` | `TextToUnsignedLongWithState`, `TextToUnsignedLong` | `strtoul` |
| `08812998`, `08812E64` | `TextToLongLongWithState`, `TextToUnsignedLongLongWithState` | `strtoll`, `strtoull` (answers in r2:r3) |
| `088126F8`, `08812738` | `TextToDouble`, `TextToFloat` | `strtod` / `strtof`: call the library's reader at `088116A4` (still generated) |
| `0880E700`, `0880E7B8`, `0880EB54` | `BigNumberAlloc`, `BigNumberFree`, `BigNumberFromInt` | take one from its free list or allocate it; give it back; a one-word number |
| `0880E7E4`, `0880E8F4` | `BigNumberMultiplyAdd`, `BigNumberFromDigits` | `n * m + a` (grows the number when full); a number from decimal digits |
| `0880EB88`, `0880EDA0`, `0880EEB8` | `BigNumberMultiply`, `BigNumberMultiplyByPowerOf5`, `BigNumberShiftLeft` | `a * b`; `n * 5^k`; `n << k` |
| `0880EFF0`, `0880F058`, `0880A87C` | `BigNumberCompare`, `BigNumberSubtract`, `BigNumberQuotientDigit` | compare; `|a - b|`; the next printed digit (`b / S`, leaving the remainder) |
| `0880EA14`, `0880EA9C` | `LeadingZeroBits`, `TrailingZeroBits` | zero bits above the top 1 / below the lowest 1 (the second also shifts the word) |
| `0880F244`, `0880F368`, `0880F4CC` | `BigNumberToDouble`, `DoubleToBigNumber`, `BigNumberRatio` | between big numbers and doubles; `a / b` as a double |
| `0880F1D4`, `0880F56C` | `DoubleUnitInLastPlace`, `PowerOf10` | one unit in a double's last place; `10^n` (table up to 1e23, then multiplied by 10) |

The products and differences are worked on 16-bit halves, in the same order of reads and writes as the original, so the memory
ends up the same. One surprise kept: after subtracting, `BigNumberQuotientDigit` checks the top word as it was *before* the
subtraction to decide whether to drop zero words.

Checked: these do not run in the replays. A test-only plugin made 30,000 random calls of all 27 (big numbers built from digits,
multiplied, shifted, subtracted, divided; numbers read from random texts in many bases, with signs, `0x`, overflow; doubles read
from random decimal texts): a running hash of every answer and every big number made was the same with the swaps on and with
them skipped (`TF_DECOMP_SKIP`), and `TF_DECOMP_VERIFY` found no difference in the 13 that declare what they write.

## Graphics list setters ([gu.cpp](gu.cpp), [gu.h](gu.h))

The engine draws by writing commands for the PSP's graphics chip into a display list. The current graphics context (a pointer
at `0x088EF5E8`) holds the list's write position at +8; each command is one 32-bit word, the command number in the top byte and
the value in the low 24 bits (a float is sent as its top 24 bits). These functions each set one piece of state.

| Address | Swap | What it does |
|---|---|---|
| `08805FA0`, `08806070`, `08806158`, `08806224` | `DrawArray`, `DrawArrayN`, `DrawBezier`, `DrawSpline` | the vertex format, index and vertex addresses (each only when not zero), then the drawing command (once, or several times); then the list is handed on (`UpdateListEnd`, still generated) |
| `08805EC4` | `BeginObject` | the same set-up and a bounding-box command, then two words left free and pushed on the context's object stack (filled in when the object ends) |
| `08806378` | `CopyImage` | a block copy in video memory (source, destination, positions, size); nothing is sent when either x plus the width reaches 1024 |
| `08806300`, `0880631C` | `SetSpriteSize`, `DrawSprite` | four values kept for sprites; a sprite through the context function, then the list handed on |
| `088064BC`, `088065B8`, `08806E08` | `Viewport`, `Offset`, `PixelMask` | the viewport (half the size as the scale, y flipped, and the centre); the screen offset in 1/16 pixels; the colour and alpha bits not written |
| `0880661C`, `088066B4`, `08806688` | `Ambient`, `AmbientColor`, `Color` | the scene's ambient light; the material's ambient colour; the current colour (material setting 7) |
| `088067BC`, `088067E4`, `08806850` | `LightMode`, `LightAtt`, `LightSpot` | lighting: one colour or a separate specular one; a light's attenuation; a spot light's exponent, cut-off and direction |
| `0880695C`, `08806988`, `088069C8`, `088069F0`, `08806A1C` | `TextureFilter`, `TextureFunc`, `TextureEnvColor`, `TextureWrap`, `TextureLevelMode` | texture filtering, how the texture mixes with the colour (kept in the context), its blend colour, wrapping, mipmap mode and bias (held to -128..127) |
| `08806A74`, `08806AC4`, `08806B1C`, `08806B9C` | `TextureMapMode`, `TextureProjMapMode`, `TextureImage`, `TextureOffset` | texture mapping (kept in the context); one mipmap level's picture (sizes as powers of two) and a flush; the texture offset |
| `08806AFC`, `08806BE0`, `08806C00` | `TextureSync`, `TextureFlush`, `TextureSlope` | one-word texture commands |
| `08806C2C`, `08806C68` | `ClutMode`, `ClutLoad` | a colour palette's format and loading it |
| `08806CB8` | `Fog` | fog colour, far distance and 1 / (far - near) (0 when they are equal) |
| `08806D3C`, `08806D84`, `08806DC0`, `08806DE4`, `08806E84`, `08806EE0` | `ColorFunc`, `AlphaFunc`, `DepthFunc`, `DepthMask`, `StencilFunc`, `StencilOp` | the colour, alpha, depth and stencil tests |
| `08806EB8`, `08806F14` | `LogicalOp`, `BlendFunc` | the logic operation; blending (with its two fixed colours) |
| `08806F6C`, `08807034` | `BoneMatrix`, `MorphWeight` | a bone's 4x3 matrix; a morph weight (each after a 0xFF000000 word, as in the game) |
| `08806460`, `08806474`, `08806484` | `SetColorMaskValue`, `SetParam4C`, `SetParam50` | values kept in the context for later commands |
| `08806494`, `08806564`, `08806590`, `088065F4`, `0880665C`, `088066F4`, `08806730`, `08806758`, `08806780`, `088068EC`, `08806920`, `08806E48` | `SetParam494`, `DepthRange`, `DepthOffset`, `PatchPrimitive`, `Material`, `ModelColor`, `FrontFace`, `ShadeModel`, `Light`, `LightColor`, `TextureMode`, `Scissor` | wrappers: the same function taking the context, given the current one (most are in [gu_context.cpp](gu_context.cpp)) |

Many of these leave a value in `r2` that callers do not use (the new write position, the command word, or a part of one);
each swap leaves the same value, so the registers match the original exactly.

Checked: the two long replays (3848 and 4000 frames) reach 10 of them (the start-up set-up: viewport, offset, scissor, depth,
front face and the context values), with `TF_DECOMP_VERIFY` clean. A test-only plugin pointed the current context at a scratch one
and made 40,000 random calls of all 57: a running hash of `r2`, the context block and every list word written was the same with
the swaps on and skipped (`TF_DECOMP_SKIP`), and `TF_DECOMP_VERIFY` was clean.

## Graphics library: context functions, start-up, callbacks ([gu_context.cpp](gu_context.cpp), [gu.h](gu.h))

The library keeps a state block at `0x088EF5A0` (+12 set when the list is not drawn straight by the chip, +24 the chip's list
id, +72 the current context pointer) and five contexts of 252 bytes from `0x088EF5EC`.

| Address | Swap | What it does |
|---|---|---|
| `08807070` | `CtxSignal` | a signal command (behaviour 1, 2 or 3, a 16-bit value) and an end; 3 also ends the frame |
| `08807B18`, `08807BC0` | `CtxDepthRange`, `CtxDepthOffset` | the depth range and offset (both kept in the context) as the viewport's z scale and centre and the smaller / larger depth |
| `08807C6C` | `CtxPatchPrimitive` | what curved surfaces are cut into (points, lines or triangles) |
| `08807CDC`, `08807D40` | `CtxModelColor`, `CtxMaterial` | the model's glow, ambient, diffuse and specular colours; the material colours named by a mask (1 ambient, 2 diffuse, 4 specular) |
| `08807DD0`, `08808058` | `CtxFrontFace`, `CtxShadeModel` | which way round faces the camera; flat or smooth shading |
| `08807DFC` | `CtxLight` | a light's position and kind |
| `08807E90`, `08807EE4`, `08807F38`, `08807F50` | `CtxLightColor` and the three pieces its jump table enters | one or two of a light's colours (1 ambient, 2 diffuse, 3 both, 4 specular, 6 diffuse and specular) |
| `08807F94` | `CtxTextureMode` | texture mode and pixel format, then a texture flush |
| `08807FD8` | `CtxScissor` | the scissor rectangle (kept as corners), sent only while the scissor is on |
| `08808130` | `InitContexts` | the start: the state block and the five contexts set to their defaults (a 480 x 272 screen) |
| `0880823C` | `UpdateListEnd` | after a draw: when the chip draws the list as it is written and no object is open, tells it how far the list goes (`sceGeListUpdateStallAddr`) |
| `08808084`, `08808100` | `SignalHandler`, `FinishHandler` | the chip's callbacks: a signal id kept in a ring of 16, the game's callback called and the event flag set; the finish callback |
| `088086F0`, `0880874C`, `08808760`, `0880877C` | `DebugOpen`, `DebugToggle`, `DebugSetDisplay`, `DebugSetDraw` | the debug text screen: open it (video memory address; its flush, toggle and two settings functions become the display hooks), show / hide it, its display and drawing settings |
| `08808790` | `SetVblankHandler` | installs and turns on a vertical-blank handler, or removes it |

Checked: a test-only plugin made 30,000 random calls of all 24 on a scratch context and scratch callback blocks (the game's own
state, debug settings and display hooks saved and put back): a running hash of `r2`, the context, the list and every other
place they write was the same with the swaps on and skipped, and `TF_DECOMP_VERIFY` was clean. Not covered by direct calls:
`UpdateListEnd` telling the chip (it would send the scratch list; it runs on every draw in the replays),
`SetVblankHandler` installing a handler (only removing one was called), and the signal and finish callbacks calling a game
callback.

## Graphics library: current-context setters, buffers, states, callbacks ([gu_state.cpp](gu_state.cpp), [gu.h](gu.h))

| Address | Swap | What it does |
|---|---|---|
| `08805690`, `088056BC`, `088056E4`, `08805710` | `PatchDivide`, `ColorMaterial`, `SpecularPower`, `TextureScale` | how finely curves are cut; which material colours follow the vertex colour; specular sharpness; texture scale |
| `08805754` | `SetDisplayHooks` | installs four display hooks (flush, toggle, display settings, drawing settings) and calls the last two with the current settings |
| `088057C0` | `Term` | stops the library (event flag and chip callback removed) |
| `08805838`, `08805ACC` | `SyncAll`, `SendStallAddress` | wait until the chip has drawn everything; tell the chip how far the list goes |
| `08805854`, `088058FC` | `GetMemory`, `CheckList` | reserve space inside the list (a jump over it); how many bytes of the list are written |
| `08805960`, `08805998` | `Signal`, `SetCallback` | a signal in the current list; the game's signal (1) or finish (4) callback |
| `088059D4`, `088059F4` | `Break`, `Continue` | pause and resume the chip |
| `08805A10` | `SetStateWord16` | keeps a value in the state block (+16) |
| `08805AE8` | `Display` | screen on (shows the display buffer) or off |
| `08805B54`, `08805BC8`, `08805C84`, `08805CD4` | `DrawBufferAll`, `DrawBuffer`, `DrawBufferList`, `DepthBuffer` | the draw / display / depth buffers |
| `08805D28`, `08805D80`, `08805DDC`, `08805E68`, `08805E8C` | `Enable`, `Disable`, `SetStatus`, `GetStatus`, `GetAllStatus` | turn a drawing state on or off (kept as bits) and read it back |
| `08805E98` | `SetMatrix` | a matrix on the current context |

`Enable`, `Disable`, `SetMatrix` and `SetDisplayHooks` load `0x088F0000` into `r2` before calling on; the switch they call
leaves `r2` alone for states 22 and up (and the matrix call for kinds above 3), so the swaps leave the same.

Checked: a test-only plugin made 30,000 random calls of 24 of them (the current context pointed at a scratch one, the
chip never told about the scratch list, the game's own state put back after every call): a hash of `r2` and everything
written, kept per function, was the same with the swaps on and skipped, and `TF_DECOMP_VERIFY` was clean, as it was in
two long replays. Not covered by direct calls: `Break` and `Continue` (they would pause the real chip; not reached in the
replays), `Term` stopping the library (only the "not started" answer), and the float setters with varied values (they ran
with the floats the game had in its registers).

## Graphics library: frame steps ([gu_frame.cpp](gu_frame.cpp), [gu.h](gu.h))

| Address | Swap | What it does |
|---|---|---|
| `08804F54` | `WaitSignal` | waits until the chip has passed a signal id (looks in the ring of the last 16, else waits on the event flag) |
| `08805008` | `CallList` | calls another list: a call command, or in call mode 1 (state +16, set by `SetStateWord16`) a "call" signal and an end |
| `088050BC` | `SendList` | hands a list to the chip, at the end or the head of its queue; keeps the chip's id for it (state +28) |
| `08805160` | `DisplayBuffers` | the display settings (format, size, display buffer, width), the display mode, and the buffer shown while the screen is on |
| `0880523C` | `SwapBuffers` | the frame's end: draw and display buffers trade places; the display hooks are called around it |
| `08805304` | `DrawBufferSet` | the draw buffer (commands, every context, the kept settings); a depth buffer is placed after it if none is set |
| `0880541C` | `SetAllStatus` | all 22 drawing states at once from a set of bits |
| `088054C8` | `SetDither` | the 4 x 4 dither pattern |
| `088055F4` | `EndObject` | closes the innermost object (its placeholder becomes a jump to here) |

Checked: a test-only plugin made 30,000 random calls of all but `SendList`: the hash of `r2` and everything written, per
function too, was the same with the swaps on and skipped and under `TF_DECOMP_VERIFY` (`WaitSignal` only with the id already
in the ring, so it never waited on the real flag). `SendList` would hand a real list to the chip, so it was checked in the
replay: all 15 screenshots of a full session were identical with the swaps on and skipped. Under `TF_DECOMP_VERIFY` its only
difference is the chip's list id one higher, because the original and the swap each send the list.

## Small one-line functions ([small.cpp](small.cpp), [small.h](small.h))

Functions whose whole body is one step, written with four macros: `ANSWER` (a fixed number, e.g. the region code 6 or the
system save size 0xFCA8), `NOTHING` (an empty step), `FIELD` (one word of the object given) and `STORE` (the second argument
into one field), plus `FloatAbs` and `SoundHandleRelease`. Each address and meaning is in the file's comments.

Checked: 10,000 random direct calls (on a scratch block of random words, with `r2` randomised before each call) gave the
same hash with the swaps on, skipped and under `TF_DECOMP_VERIFY`; a deliberate mistake changed it; a long replay with
verify was clean (13 reached). `FloatAbs` works on float registers, which the test cannot set or read: marked done.

## Wrappers ([wrappers.cpp](wrappers.cpp), [small.h](small.h))

Functions that only pass the call on to another function, often after setting one argument (for example, the music stop
passes on to the music fade with a time of 0). The macro `PASS` covers the ones that change nothing. The arguments and the
result pass through unchanged. Also here are the C library's number format table, the screen effect's setting (0x088F8880)
and the current camera (0x08901A60).

Checked:
- A test-only plugin caught every destination with a hook that records the arguments arriving and answers a made-up result,
  then made 20,000 random calls, each function at least 515 times. The hash was the same with the swaps on, skipped and
  under `TF_DECOMP_VERIFY` (`aec6e69b5d461030`), and a deliberate mistake changed it (`da47dbf8668c45c2`).
- The four that pass on to system functions (file close and seek, the movie buffer, the movie event flag) cannot be caught
  that way. They are reached in a full replay, which gave 15 of 15 identical screenshots with the swaps on and skipped.

## Engine settings ([settings.cpp](settings.cpp), [small.h](small.h))

Functions that read (`GET`) or store (`SET`) one word at a fixed address, or give the address of an engine block (`BLOCK`).
Examples are the frame counter, the draw list start, the matrix mode and four system values. The addresses are in
`small.h`. There are also 14 short steps: storing two fields of a model, a GIM picture or a movie, or setting one argument and
passing the call on (the ambient light, texture set memory, file reads, matrix sending, waking the script thread, the movie's
event flag).

The read-only ones (here and in `small.cpp`) are marked pure, so `TF_DECOMP_VERIFY` compares them too. Before this it
silently skipped swaps that were neither pure nor listed their memory.

Checked:
- A test-only plugin filled every setting with random values and caught every BOOT destination with a hook, then made
  20,000 random calls, each function at least 431 times. The hash was the same with the swaps on and skipped
  (`f3550f2351dec9a8`), and a deliberate mistake changed exactly the function it was put in.
- Under `TF_DECOMP_VERIFY` there were no differences. Only the ambient light's hash differs there, because verify runs its
  destination twice.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  26 of the 45 are reached in it.

## More short steps ([steps11.cpp](steps11.cpp), [small.h](small.h))

Sound commands for five fixed sound groups (the group ids FEF7–FEFB, each with a "0" form and a "value" form), starting the
sound thread, network settings (alive, watch, state, sync mode, player count and number), 2D vector helpers that use the float
registers, the values the screen, depth and stencil buffers are cleared to, two sorting comparisons, and the effect system's
"remove all" and "pause" requests.

Trap: the game loads an address's upper half rounded up when its lower half is negative (0x08E3C1F8 is loaded as 0x08E40000
minus 0x3E08). `SET` leaves r3 the same way. `TF_DECOMP_VERIFY` does not compare r3; the direct-call test does.

Checked:
- A test-only plugin filled every setting with random values and caught every BOOT destination with a hook, then made
  20,000 random calls, each function at least 470 times. The hash was the same with the swaps on, skipped and under
  `TF_DECOMP_VERIFY` (`4d0726dd2ac13825`), and a deliberate mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  14 of the 40 are reached in it.
- Marked "done", not "verified":
  - the three float helpers, because the test can neither set nor read float registers;
  - `NetHoldDelete`, because it deletes a system memory pool and is never reached.

## Object fields ([fields.cpp](fields.cpp), [small.h](small.h))

Short steps on engine objects:
- the movie reader and the video and sound queues (attach, start, free room);
- card pictures and lists (loaded mark, table address, drawing, clearing, the top list count, whether card information is shown);
- modules (compare, add or remove a user);
- sound (heap reserve and free, music play and fade, data addresses, list start, random seed, mute flag).

Also: 2D, 3D and colour setters, float "absolute" and "not a number", hooks that are installed and give back the previous
one, video memory reset, and the 96 request flags.

Checked:
- A test-only plugin filled every setting with random values and caught every BOOT destination with a hook, then made
  20,000 random calls, each function at least 482 times. The hash was the same with the swaps on, skipped and under
  `TF_DECOMP_VERIFY` (`155d8110403a5b6f`), and a deliberate mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  23 of the 38 are reached in it.
- The two float helpers are marked "done", because the test can neither set nor read float registers.

## More objects ([objects.cpp](objects.cpp), [small.h](small.h))

- 2D, 3D and 4D vector and colour setters, a 2D zero test, and a 3x3 trace.
- File helpers: the short form of the asynchronous read, the directory table, the disc path test, and decompression (which
  keeps one answer on its own small stack frame).
- Video memory in use, the GIM picture check, setting a request flag, and the default system state callbacks.
- The font object's settings (colour, flags, extra line space, cursor), which sit 0x50000 bytes into the object.
- Music play from a position, the sound channel reset, the network control reset, and a player's record.

Checked:
- A test-only plugin aimed the font and directory pointers at a scratch block, randomised the settings and caught every
  BOOT destination, then made 20,000 random calls, each function at least 692 times. The hash was the same with the swaps
  on, skipped and under `TF_DECOMP_VERIFY` (`48d260480388f0b0`); it also covers r4, r5, sp and ra. A deliberate
  mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
- The 3x3 trace is marked "done", because the test can't read float registers. The functions that use the vector unit
  or the system clock are left for a later batch.

## Small stack frames ([frames.cpp](frames.cpp), [small.h](small.h))

Many short functions open a 16-byte stack frame, keep the return address in it, call one or two other functions and
adjust the answer. `framed()` does exactly that, so the stack and the return address are the same as in the game.
- Save data parts: 0883D698 answers the save data block; these add the offset of one part (name, duel records, decks,
  configuration, deck slots, deck names) or read the partner count.
- C library steps (clean-up, locale, formatted input), movie control and disc steps, sound object checks.
- Small field steps: audio output settings, sound faders and callbacks, a picture time slot, card picture close, the
  network transfer setup and this console's record bytes.

Checked:
- The direct-call plugin hooks all 13 destinations, and the save data hook answers a scratch address. It made 20,000
  random calls, each function at least 512 times. The hash was the same with the swaps on, skipped and under
  `TF_DECOMP_VERIFY` (`857a40a12419a61b`), and a deliberate mistake changed the hash (it spread to all of them, because the game itself uses that function before the test starts).
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
- The first try of the picture time slot reused r4 after changing it, and the full replay crashed. The fix keeps the
  arguments in local values first.

## Lookups ([lookups.cpp](lookups.cpp), [small.h](small.h))

- Cards: the level and attribute (bytes 5 and 4 of the card data from 0884B4F8), and tests for one attribute or icon
  value or one card id.
- The font object's flag bits and its layer byte.
- Save data fields (next day, settings bits, current deck).
- Sound entry bytes and group data from the sound object list.
- Movie queue peeks and signals, the effect file tag "EHP", the pad repeat value, the script callbacks and the C library
  clean-up.

Checked:
- The direct-call plugin aimed the font, sound list and queue pointers at a scratch block and hooked 6 destinations. It
  made 20,000 random calls, each function at least 519 times. The hash was the same with the swaps on, skipped and under
  `TF_DECOMP_VERIFY` (`b6d70cb4a5f464d3`), and a deliberate mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.

## Bit fields and small steps ([fields2.cpp](fields2.cpp), [small.h](small.h))

- Bit fields read from the card data, the settings bytes in the save data and the sound object list's entries and groups.
- Bytes 0 to 2 of this console's own network player record.
- The four graphics slot marks (clear all, mark the current matrix mode's slot).
- Clearing a movie object's pending word, copying a module's four-word area, and the "double is not a number" test.

Checked:
- The direct-call plugin aimed the sound list and font at a scratch block, randomised the slot marks and hooked the card
  data and save data destinations. It made 20,000 random calls, each function at least 822 times. The hash was the same
  with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`ffeea6d7d8a382aa`), and a deliberate mistake changed exactly
  that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.

## Small steps ([steps.cpp](steps.cpp), [small.h](small.h))

- Save data: settings bytes, the current deck number, deck names, flag bytes, words of the save state, and copies of
  its parts to and from a buffer (and clearing the deck block).
- Vectors: copies, "is zero" tests, absolute value, and zeroing two 2D vectors.
- Drawing and script tables: storing four drawing values, the draw list start per layer, the current script thread's
  words and its wait.
- The font's write pointer and two settings bytes, a movie reset, sound mute on and off, and an unaligned word read.

Checked:
- The direct-call plugin hooked the 9 destinations (save state, deck block, copy, clear, volume and others). It aimed the
  save state at a scratch block and randomised the drawing, movie, script and sound words. It made 20,000 random calls,
  each function at least 514 times. The hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY`
  (`b88d8edb1747f90b`), and a deliberate mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.

## Short call chains ([chains.cpp](chains.cpp), [small.h](small.h))

- Lookups that ask another function for a record and read one field: card tables (by the card's index), save data
  entries and items, sound cues (with the game's answer when nothing is found).
- Setters: bytes of this console's own network record, the sound heap (set and restore).
- Chains of two or three calls: text box reset, module open, texture steps, the network start call, the card
  information screen, the movie queue step and a system information copy.
- Leaf steps: the font's two settings bytes, "store if positive", 3D vector negation, zeroing to a 64-byte boundary and
  the card group table.

Checked:
- The direct-call plugin hooked 22 destinations. Record finders answered a scratch block, or sometimes nothing (0). It
  made 20,000 random calls, each function at least 525 times. The hash was the same with the swaps on, skipped and under
  `TF_DECOMP_VERIFY` (`217ae8550d38cb2f`), and a deliberate mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.

## More call chains ([chains2.cpp](chains2.cpp), [small.h](small.h))

- Save data: bits of save items (with the game's answer when there is no item), the flag word's bits (test and set),
  marking the current deck and halfwords of deck slots.
- This console's own network record (byte 2 and the first word), the network handle call and the pad idle test.
- C library wrappers that turn their first argument into a handle and pass the call on.
- Movie status bits (asked from 08850C00, which writes the status word to the stack).
- The second random number step (state * 0x343FD + 0x269EC3), "double is infinite", 4D vector absolute value.
- Effect flag calls, the font's pending word, module load and free sets, and clearing the effect table and script area.

Checked:
- The direct-call plugin hooked 25 destinations. Record finders answered a scratch block or sometimes nothing, and the
  movie status hook wrote its word. It made 20,000 random calls, each function at least 521 times. The hash was the
  same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`19fc3f8b4eee832a`), and a deliberate mistake changed
  exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.

## Third call chain set ([chains3.cpp](chains3.cpp), [small.h](small.h))

- Save data: setting marks in save items, settings bits (low 3, top 2, a 4-bit value) and a save entry byte.
- Cards: four card text lookups (text number + 500/530/550/570, the empty text for card 0), two card list
  entries and a card state byte update.
- Sound: clearing the 16 sound slots, a channel field, a cue pair, an object key and a conditional start.
- Movie status bit 8, the movie name check, the module table search, the fade step, the pad repeat bytes,
  this console's network record copy and a network control word.
- Small checks: 1 or 2, a gzip header, a C library flush, a small block free, a graphics jump write and the font's
  low-water word.

Checked:
- The direct-call plugin hooked 17 destinations. It made 20,000 random calls, each function at least 517 times. The
  hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`322c54cd145e71db`), and a deliberate
  mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
- Two slips were caught on the way:
  - The search's compare routine is handed over as a value, so it must stay the game address (not `off()`).
  - 088486EC lowers its word rather than raising it. Verify could not see this, because the word sits outside the
    declared regions, but the skip comparison did.

## Fourth call chain set ([chains4.cpp](chains4.cpp), [small.h](small.h))

- Save data: three more settings bit setters, a save entry's low bits, a save state halfword, "open or make" for a save
  item, and the system flag word.
- Cards: the card index lookup (for card numbers from 4000 on) and two card number checks.
- Effects: setting up the effect area, loading an effect slot, and three "kind 5" effect steps.
- Movie queue: storing a value and taking the next one (a ring of words with a read and write index).
- Network: setting up the local block, sending unless blocked, and two request steps.
- Sound: the current entry, applying an entry, scale clamping, the average loudness of 256 samples and a few calls.
- Matrices: the 2x2 identity check and the 4x4 copy. Also two C library wrappers and a module step with a stack buffer.

Checked:
- The direct-call plugin hooked 33 destinations. It made 20,000 random calls, each function at least 473 times. The
  hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`2d3f625af3f937e1`), and a deliberate
  mistake changed exactly that function.
  - After the test, the game later stops in every mode alike, the swaps skipped included. The random calls leave game
    memory changed, so this is not about the swaps.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
- Slips caught on the way: the card index check was the wrong way round, and the queue's divide must copy the
  processor's rules for a size of 0.

## Fifth call chain set ([chains5.cpp](chains5.cpp), [small.h](small.h))

- Font: six flag bit setters, the font size, the font texture and reserving words in the font's draw list.
- Modules: six "two step" module calls (kinds 0 to 5) and the "all modules loaded" check.
- Maths: copying and turning a 3x3 matrix on its side.
- Text: two "starts with this word" checks, a network entry name copy and a sound name builder.
- Other: three queries that answer through a stack word, a set-up chain, a save record address, two script
  "find and run" calls, a script slot set-up, the pad repeat delays, a GPU command, a card record field and two C
  library stream helpers.

Checked:
- The direct-call plugin hooked 25 destinations. It made 20,000 random calls, each function at least 504 times. The
  hash was the same with the swaps on and skipped (`26646b469afc2a95`), with 0 verify mismatches.
  - A deliberate mistake changed exactly that function.
  - Under `TF_DECOMP_VERIFY` the end hash differs for three functions that declare memory regions (font size, font
    texture, pad repeat), though no mismatch is reported. Verify runs both versions, so this looks like the
    checker's own doing; it is not yet explained.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.

## Sixth call chain set ([chains6.cpp](chains6.cpp), [small.h](small.h))

- Cards: three more 9-bit record fields (times 10, with 0 or 0xFFFF for "none"), a card flag bit, three
  "is one of these three cards" checks and a check that skips card 6084.
- Graphics: five graphics table loads with fixed sizes and data, one GPU command word and adding a mark letter to a
  text.
- Sound: starting a sound job, the current entry's word and halfword, setting the level and clearing a voice.
- Movie: two status checks and two queue peeks.
- Memory and C library: a simple allocator, freeing a heap slot, an offset table lookup, a four-value wrapper and
  setting the two C library routine slots.

Checked:
- The direct-call plugin hooked 20 destinations. It made 20,000 random calls, each function at least 647 times. The
  hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`fe7526c60629c663`), and a deliberate
  mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (13 of the 29 reached).

## Seventh call chain set ([chains7.cpp](chains7.cpp), [small.h](small.h))

- Graphics: ten senders that build one GPU command word (a kind byte plus a value, or two values) on the stack and
  send it, five drawing wrappers (a rectangle drawn from its size and place, two "get the owner and pass five values
  on" wrappers and a chain of five drawing state steps) and a file header word.
- Sound: one step of the sound random number state and setting a sound entry (a value scaled by 10/58).
- Movie: pushing a value onto a movie queue (the index wraps with the MIPS divide's remainder).
- Save data: resetting all 48 save entries, working out the save checksum, storing the player name and setting one
  short value of a save entry.
- Lists and slots: a module table lookup, finding a free slot among 16, adding to a linked list, freeing a script
  slot's 16 memory slots, and calling a module when it reports ready.

Checked:
- The direct-call plugin hooked 22 destinations (the GPU send hook also folds in the word it is given). It made 20,000
  random calls, each function at least 646 times. The hash was the same with the swaps on and skipped
  (`ee0baab7b8416351`), with no verify mismatch, and a deliberate mistake changed exactly that function. Under
  `TF_DECOMP_VERIFY` only the save checksum's hash differs: verify runs it twice, so the second run always reports
  "unchanged".
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (16 of the 29 reached).

## Eighth call chain set ([chains8.cpp](chains8.cpp), [small.h](small.h))

- Graphics: five more GPU command word senders (three values packed with a kind byte, a five-value word and a pair of
  words), storing a command word while noting each new command kind once, and setting a display mode.
- Files: halfword +74 of a file header and a file's count less one.
- Save data: the address of a save entry, getting and setting one of three save halfwords, one word of the save slot
  record, and filling in a 96-byte save info block that goes through five steps.
- Cards: copying a card's three table halfwords, two halfword reads from the card list, five "is the card one of
  these four" checks and a two-step card check.
- Slots and lists: searching a 16-slot ring (from its start slot, wrapping) and asking whether any slot is used,
  finding a free 40-byte entry, linking a handler in front of the current pair, a module entry address and taking
  the next queue entry.
- Sound: a random number below n and posting sound job 7.

Checked:
- The direct-call plugin hooked 21 destinations. It made 20,000 random calls, each function at least 572 times. The
  hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`354a0d5e10797b39`), and a deliberate
  mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (16 of the 31 reached).

## Ninth call chain set ([chains9.cpp](chains9.cpp), [small.h](small.h))

- Graphics: three two-word GPU command senders (the low 24 bits and the top 8 bits of a value), running a GPU job and
  putting back a saved GPU state, two panel drawing chains, raising a draw item's level, setting the text area and a
  "get the owner and pass six values on" wrapper.
- Sound: a sound object's 16-byte entry and word, finding a sound slot by id and running a sound bank's routine.
- Save data: one of three save halfwords, the save table entry with the highest count and bit 3 of the save flags.
- Other: noting the current error context object, an event step for kind 5 and the movie start chain.

Checked:
- The direct-call plugin hooked 28 destinations. It made 20,000 random calls, each function at least 997 times. The
  hash was the same with the swaps on and skipped (`24c43352a3b145df`), with no verify mismatch, and a deliberate
  mistake changed exactly that function. Under `TF_DECOMP_VERIFY` only the GPU state restore and the error context
  hashes differ: both change a stored value, and verify runs them twice.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (9 of the 19 reached).

## Tenth call chain set ([chains10.cpp](chains10.cpp), [small.h](small.h))

- A random number from lo to hi (two unsigned divides, with the MIPS rules for dividing by 0).
- Save data: whether any of 75 save checks answers non-zero, and raising one of 24 save bytes to a bigger value.
- Setup: resetting a stream's state and filling in a thread block that makes its three parts.
- A third panel drawing chain, an event step that applies a kind 5 event when its id matches, a check that a matrix
  is the identity, and a lookup in an 83-pair table (3 when the key is missing).

Checked:
- The direct-call plugin hooked 11 destinations. It made 20,000 random calls, each function at least 2,154 times. The
  hash was the same with the swaps on and skipped (`747175f019df73b0`), with no verify mismatch, and a deliberate
  mistake changed exactly that function. Under `TF_DECOMP_VERIFY` only the stream reset's hash differs, because verify
  runs it (and its inner call) twice.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (2 of the 9 reached).

## Eleventh call chain set ([chains11.cpp](chains11.cpp), [small.h](small.h))

- Save data: setting a mark with an 8-bit value beside it, storing one value of the third save triple, and putting the
  default settings in place.
- Two system call wrappers: they clear the error code, make the call and, when it fails with an error code, store it.
- A sound cue start (find, stop, play again), a draw block reservation (48 bytes per item, answered after a 32-byte
  header), card texts 701 to 737, and an event step that builds a transform and applies it to two objects.

Checked:
- The direct-call plugin hooked 19 destinations. It made 20,000 random calls, each function at least 2,162 times. The
  hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`f385fda2fc225529`), with no mismatch,
  and a deliberate mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (4 of the 9 reached).

## Twelfth call chain set ([chains12.cpp](chains12.cpp), [small.h](small.h))

- A record queue push (four halfwords per record), ORing a byte list into 16-byte entries, and a 3-bit field in an
  entry's first byte.
- Graphics commands 0xD8, 0xD9 and 0xDA sent together, and 0xC0 with stored base bits (the value is remembered).
- Sound cue volumes (the value is scaled by 4129/128), a third system call wrapper that keeps the error code, and two
  C library calls that first make sure the library's thread block is set up.
- A pair pick: six pairs are copied to the stack, one is picked and two answers about it are joined into one word.

Checked:
- The direct-call plugin hooked 19 destinations. It made 20,000 random calls, each function at least 1,760 times. The
  hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`e9b5b63da397c143`), with no mismatch,
  and a deliberate mistake changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (6 of the 11 reached).

## Thirteenth call chain set ([chains13.cpp](chains13.cpp), [small.h](small.h))

- Save data: storing a halfword of the second save triple, reading halfword i of a save entry, and a 2-bit field in
  an entry's third byte. A check that no module record is busy.
- Graphics command 0xB0/0xB1 (a 32-bit address split 24 + 8 bits) with 0xC4, and a font layout call that fills a
  72-byte request with the font's two colours.
- Two kind 5 event steps (copying the event's words into the event buffer; turning two 3-value points into 4-value
  ones), three more system call wrappers that keep the error code, and one that stores error 138 when the call fails.

Checked:
- The direct-call plugin hooked 15 destinations. It made 20,000 random calls, each function at least 1,577 times. The
  hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`2918b9c918984f92`), with no mismatch,
  and a deliberate mistake changed exactly that function.
- The first mistake test was not caught: the plugin's graphics hook only looked at the first two words sent. It now
  looks at every word; batch 29's three-word command was re-checked with it (on = skipped).
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (4 of the 12 reached).

## Fourteenth call chain set ([chains14.cpp](chains14.cpp), [small.h](small.h))

- A full-screen (480 x 272) colour fill that is skipped for a fully clear colour, and storing a width and height in
  a file's header.
- A sound level of v * 10 / 58 (86 for a negative v), and attaching a value to a free sound object that is waiting.
- An object check on two flag bits and a word, and graphics commands 0x55, 0x58, 0x56 and 0x57 sent together.
- Two stream calls: a read that adds the count to the stream's position and a seek that stores it; both clear the
  stream's 0x1000 flag when the call fails.

Checked:
- The direct-call plugin hooked 14 destinations; its graphics hook reads every word sent. It made 20,000 random calls,
  each function at least 2,429 times. The hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY`
  (`7e723706e449942d`), with no mismatch, and a deliberate mistake in the fourth word changed exactly that function.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (5 of the 8 reached).

## Fifteenth call chain set ([chains15.cpp](chains15.cpp), [small.h](small.h))

- A frame counter that counts a second time when a wanted value matches a table entry, and a cleared 140-byte
  panel request of kind 3 that is filled in and sent.
- A save value kept within 0..8000, and a sound step of (value << 15) / 15 that is 0 while the sound is busy.
- A block for n 92-byte items with a 12-byte header, cleared after it is made.
- The last '.' in a file name, the font's line width (size * scale / 20, plus 448 with one flag), and reading the
  next character of a 16-bit text, joining surrogate pairs and replacing broken ones.

Checked:
- The direct-call plugin hooked 16 destinations and made 20,000 random calls, each function at least 2,439 times.
  The hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`635e1160447f03fb`), with no
  mismatch. A deliberate mistake in the font width changed only that function, and verify flagged only it.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (4 of the 8 reached).

## Sixteenth call chain set ([chains16.cpp](chains16.cpp), [small.h](small.h))

- Getting a handle and passing it on with seven more arguments.
- The bits of the first n free sound slots, a sound's 32-byte record inside its group, the sound player's state
  (2, 1 or 0) and starting a sound group with a note entry.
- The last entry of a panel when it has the wanted kind (else 15), and freeing every frame slot that is no longer
  busy.
- The steps on entering a scene: its timing (30 or 60 a second), its setup, two values, its area and two resets.

Checked:
- The direct-call plugin hooked 23 destinations and made 20,000 random calls, each function at least 2,450 times.
  The hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`38ff6fb6c2f176c1`), with no
  mismatch, and a deliberate mistake in the panel's last value changed exactly that function. Active swaps went from
  1,816 to 1,824.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (3 of the 8 reached).

## Seventeenth call chain set ([chains17.cpp](chains17.cpp), [small.h](small.h))

- Two effect commands: kind 5 runs the effect with three stored values (the second also passes more), kind 6 clears
  the effect pair.
- Reading the width and height from a file's header (both -1 without a file), and putting the header's size back to
  its start value before sending the file on again.
- Filling a name with 1 to 8 random capital letters, setting or clearing a save entry's 0x80 flag, and finding the
  280-byte sound record that a sound id points to.

Checked:
- The direct-call plugin hooked 19 destinations and made 20,000 random calls, each function at least 2,806 times.
  The hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`4c5200cd7e7f9e33`), with no
  mismatch. A deliberate mistake in the sound record size changed only that function, and verify flagged only it.
  Active swaps went from 1,824 to 1,831.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (2 of the 7 reached).

## Eighteenth call chain set ([chains18.cpp](chains18.cpp), [small.h](small.h))

- Two packed graphics commands: one sends 0xDF, 0xE0 and 0xE1 words together, the other sends 0xC0 and 0xC1 words
  and keeps the new 0xC0 base.
- A screen mode check that asks the mode reader for a change and then sets mode -1 or 33, and a search of the sorted
  16-byte file table that answers an entry's second word (and stores its third).
- Swapping a stream's limit 0 or 1 for a new value, and writing one character into 16-bit text (as two halves above
  0xFFFF, the replacement character for values that cannot be written).

Checked:
- The direct-call plugin hooked 21 destinations and made 20,000 random calls, each function at least 3,257 times.
  The hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`ef870a59da57a0be`), with no
  mismatch. A deliberate mistake in the third command of the 0xDF group changed only that function. The first draft
  of the text writer left two spare registers different from the original; the plugin caught it and it was fixed.
  Active swaps went from 1,831 to 1,837.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (3 of the 6 reached).

## Nineteenth call chain set ([chains19.cpp](chains19.cpp), [small.h](small.h))

- Three checks that answer 1 for six particular card ids each.
- Taking an item out of a two-way linked list (the links are read again after every write, as the original does, so
  an item that points at itself ends the same way) and lowering the list's count.
- Adding to a save entry's value and keeping it between 0 and 8000, running the effect for kind 5 with three stored
  values, and finding the address of a card's word in the system save (0 for no card or a card with attribute 9).

Checked:
- The direct-call plugin hooked 22 destinations and made 20,000 random calls, each function at least 2,789 times.
  The hash was the same with the swaps on, skipped and under `TF_DECOMP_VERIFY` (`2aae9e4655268a8a`), with no
  mismatch. The first draft of the list removal read the links only once; the skip comparison caught it and it was
  fixed. A deliberate mistake in one card id changed only that check, and verify flagged only it (75 times).
  Active swaps went from 1,837 to 1,844.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (1 of the 7 reached).

## Twentieth call chain set ([chains20.cpp](chains20.cpp), [small.h](small.h))

- A check that answers 1 for six particular card ids, and how much of a playing sound cue (kinds 3 and 4) is left.
- Reading one character of 8-bit (UTF-8) text, with the replacement character for a bad first byte.
- Opening (kind 5) and closing (kind 6) the kept effect handle, and marking the picked card when it has save bit 3
  and a count of at least 2.
- Writing bytes straight to a C library stream's file (an append stream seeks to the end first), and releasing a
  music channel (stopping its music if it still plays).

Fix in this batch: `TextNextChar16` (batch 32, [chains15.cpp](chains15.cpp)) and `TextPutChar16` (batch 35,
[chains18.cpp](chains18.cpp)) read the replacement character from 0x088F7F68; the original reads it from 0x088F8058.
Both addresses held the same value in the earlier tests, so they matched. The test now fills both addresses with
different values and puts the old address back into a test build: the hash changes at `TextNextChar16`.

Checked:
- The direct-call plugin hooked 27 destinations and made 20,000 random calls over the 7 new functions and the two
  fixed text functions, each at least 2,183 times. The hash was the same with the swaps on, skipped and under
  `TF_DECOMP_VERIFY` (`61861578aad5451b`), with no mismatch. A test build with a deliberate mistake in one card id
  and the old address changed only those two functions, and verify flagged the card check.
  Active swaps went from 1,844 to 1,851.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (`StreamWriteRaw` and `TextNextChar16` reached).

## Twenty-first call chain set ([chains21.cpp](chains21.cpp), [small.h](small.h))

- Pushing a script thread record (three words; the index is read again after each store, as the original does).
- Reading the next part of a movie: up to 2048 bytes at once, or posting a 2048-byte read that calls back into the
  small reader (0x088520AC) when it is done.
- A card icon check (1 for icons 2 and 3, 0 for icon 0, otherwise a further check), and copying texts 12 to 15 into
  the profile.
- Counting the lines of a text up to the first empty one, sorting 16-bit values from largest to smallest, and a sum
  of n terms that start at 7 and each grow by a seventh.

Checked:
- The direct-call plugin hooked 26 destinations and made 20,000 random calls, each function at least 2,796 times.
  The hash was the same with the swaps on and skipped (`8313fa806a1fa3d9`). A deliberate mistake in the growing sum
  changed only that function. `TF_DECOMP_VERIFY` only checks swaps marked pure or with listed memory: the growing
  sum is now marked pure, and verify flagged the mistake there (2,220 times) and nothing in the correct build.
  Active swaps went from 1,851 to 1,858.
- The first full replay stopped at the first movie read: the callback address was written as 0x088540AC (the direct
  test hooks the read, so it could not see this). With 0x088520AC the replay gave 15 of 15 identical screenshots with
  the swaps on and skipped, and a long verify replay was clean (`MovieReadChunk` and `ProfileTextsCopy` reached).

## Twenty-second call chain set ([chains22.cpp](chains22.cpp), [small.h](small.h))

- Sending graphics command 0xC9 (the kept high value with two packed values) and keeping both values.
- Starting a sound, and when that fails without flag 0x8000, trying once more with it.
- Finding the first card id (4007 to 6957) with a given code, and passing a value through a hook while the hook
  state is on (the state is switched off unless the hook answers 1).
- Finding the 280-byte sound record an id points to (0 when the record is free or belongs to another id).

Checked:
- The direct-call plugin hooked 19 destinations and made 20,000 random calls, each function at least 3,935 times.
  The hash was the same with the swaps on and skipped (`fda7b0a6de044bc6`). The first run caught a wrong hook state
  address (0x08E3B5D4 instead of 0x08E3B4D4); addresses are now computed by a script. A deliberate mistake in the
  sound record size changed only that function, and verify (the function is pure) flagged only it, 857 times.
  Active swaps went from 1,858 to 1,863.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (3 of the 5 reached).

## Twenty-third call chain set ([chains23.cpp](chains23.cpp), [small.h](small.h))

- Making a sound id (a serial plus flag bits for "out of range" and "busy"), and finding which sound range holds a
  number in a sorted table.
- Drawing a label in style 34 or 35 for kinds 13 and 14, and seeking a movie to a frame (posting a read of that
  frame's data, or marking -1 while the movie closes).
- Swapping two blocks through a temporary block, resetting the flags of every card (ids 4007 to 6957, then a fixed
  list of 83 pairs), and the address of a field in a 396-byte record.

Checked:
- The direct-call plugin hooked 25 destinations and made 20,000 random calls, each function at least 2,787 times.
  The hash was the same with the swaps on and skipped (`377afa00baa1334a`). A deliberate mistake in the sound
  range index was flagged by verify (the function is pure) for that function only, 1,824 times. Active swaps went
  from 1,863 to 1,870.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (2 of the 7 reached in play).

## Twenty-fourth call chain set ([chains24.cpp](chains24.cpp), [small.h](small.h))

- Sending graphics commands 0x54 to 0x57 (four 24-bit values), and drawing a rectangle with coordinates scaled by 64
  on layer 0.
- Finding the rank that a value has reached, setting slot i of a table's area when it fits, and finding a 6-byte
  address in a list.
- The tier of a count (0, 1, 2 or 3 at 2, 9, 41 and 152), and a binary search for a 16-bit value in a sorted list.

Checked:
- The direct-call plugin hooked 23 destinations and made 20,000 random calls, each function at least 2,816 times.
  The hash was the same with the swaps on and skipped (`bdc68723efbaa1ca`). A deliberate mistake in the count tier
  changed only that function, and verify (the function is pure) flagged only it. Active swaps went from 1,870 to 1,877.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (2 of the 7 reached in play).

## Twenty-fifth call chain set ([chains25.cpp](chains25.cpp), [small.h](small.h))

- Giving the channels in a mask to a sound record (each channel's 12-byte entry points at the record), and a
  sound's state flags.
- Composing a 4x4 matrix from a position and two direction vectors.
- Refreshing the list of 9 peers (dropping peers in state 5 whose address is gone), and copying the name of entry n
  of a directory.

Checked:
- The direct-call plugin hooked 23 destinations and made 20,000 random calls, each function at least 3,900 times.
  The hash was the same with the swaps on and skipped (`fd7606f9c6226831`). A deliberate mistake in the channel
  entries changed the hash. None of these five are pure, so the verify run has nothing to compare here. Active swaps
  went from 1,877 to 1,882.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped (4 of the 5 reached in play).

## Twenty-sixth call chain set ([chains26.cpp](chains26.cpp), [small.h](small.h))

- Draining the graphics command list (clearing each command's mark and copying the commands out).
- Setting a list's cursor and scroll offset, and starting a card pick (keeping three values and copying the picked
  card's 8-byte info).
- Stopping every playing sound in a given range, and unlinking a movie's current chunk (moving to the next one or
  clearing the "reading" bit).

Checked:
- The direct-call plugin hooked 22 destinations and made 20,000 random calls, each function at least 3,959 times.
  The hash was the same with the swaps on and skipped (`553249fc1df59377`). A deliberate mistake in the scroll
  position changed only that function. None of these five are pure, so the verify run has nothing to compare here.
  Active swaps went from 1,882 to 1,887.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped (1 of the 5 reached in play).

## Twenty-seventh call chain set ([chains27.cpp](chains27.cpp), [small.h](small.h))

- Submitting one of two audio buffers (copying the data in, advancing the stream position around its length and
  switching buffers).
- Opening a card pick (clearing its 136-byte state and starting its fade), and resetting one of 8 voice slots.
- Checking a value against a fixed sorted list of three, and opening a file after swapping its extension.

Checked:
- The direct-call plugin hooked 24 destinations and made 20,000 random calls, each function at least 3,925 times.
  The hash was the same with the swaps on and skipped (`ba3fed5e859395ab`). A deliberate mistake in the fixed list
  check was flagged by verify (the function is pure) for that function only, 1,995 times. Active swaps went from
  1,887 to 1,892.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (2 of the 5 reached in play).

## Twenty-eighth call chain set ([chains28.cpp](chains28.cpp), [small.h](small.h))

- Running a screen effect (kind 5 only), and moving a stream on to its next chunk while dropping old links to it.
- Finding an entry in the card pick's sorted table, and opening a picture file to make it the current texture.
- Adding a one-word mode command to a command list.

Checked:
- The direct-call plugin hooked 24 destinations and made 20,000 random calls, each function at least 3,922 times.
  The hash was the same with the swaps on and skipped (`d2ade13e1daa01c5`). A deliberate mistake in the pick entry
  search was flagged by verify (the function is pure) for that function only, 1,702 times. Active swaps went from
  1,892 to 1,897.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (none of the 5 is reached in that replay, so the direct calls are the proof).

## Twenty-ninth call chain set ([chains29.cpp](chains29.cpp), [small.h](small.h))

- One tick of the repeat counters for 32 held buttons, and writing a number as 16-bit text with '0' padding.
- A check against eight fixed card numbers, and setting up the module table (filling two placeholder values).
- Setting a screen effect (kind 5 only).

Checked:
- The direct-call plugin hooked 24 destinations and made 20,000 random calls, each function at least 3,927 times.
  The hash was the same with the swaps on and skipped (`5acd0b0411c74b00`). A deliberate mistake in the card set
  check was flagged by verify (the function is pure) for that function only, 258 times. Active swaps went from
  1,897 to 1,902.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (3 of the 5 reached in play).

## Thirtieth call chain set ([chains30.cpp](chains30.cpp), [small.h](small.h))

- Counting down the timers of the 9 network peers (a peer whose timer runs out is passed on to expire).
- Two more checks against eight fixed card numbers each, and a lookup in a fixed table of 111 entries by a byte key.
- A small message handler for an on/off value (turn on, turn off, ask, copy).

Checked:
- The direct-call plugin hooked 24 destinations and made 20,000 random calls, each function at least 3,928 times.
  The hash was the same with the swaps on and skipped (`9ecd50abd00ebd52`). A deliberate mistake in one card set was
  flagged by verify (the function is pure) for that function only, 255 times. Active swaps went from 1,902 to 1,907.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (none of the 5 is reached in that replay, so the direct calls are the proof).

## Thirty-first call chain set ([chains31.cpp](chains31.cpp), [small.h](small.h))

- Writing a signed number as 16-bit text, and setting up a texture area (two special sizes: a fixed one and one
  worked out from the picture size, rounded up to 32 KB).
- Reading whole 2 KB sectors from a file, and a shadow strength from a colour (a quarter of the alpha for a dark
  colour, half for a bright one).
- Opening a movie file whose name depends on the game's language.

Checked:
- The direct-call plugin hooked 24 destinations and made 20,000 random calls, each function at least 3,956 times.
  The hash was the same with the swaps on and skipped (`cffc7a02822d540a`). A deliberate mistake in the shadow
  strength was flagged by verify (the function is pure) for that function only. Active swaps went from 1,907 to
  1,912.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (4 of the 5 reached in play). A first version had the dark and bright cases of the shadow strength swapped; verify
  and the replay (12 screenshots differed) caught it before this was published.

## Thirty-second call chain set ([chains32.cpp](chains32.cpp), [small.h](small.h))

- A second way to open a movie in the game's language (its own table of file names).
- Reading a decimal number (with an optional minus sign) from 16-bit text, stopping at the first non-digit.
- Registering a 4-byte file key: answers 0 if it is already known, otherwise adds it with its value and answers 1.
- Checking whether a 4x4 matrix is the identity (1.0 on the diagonal, 0 everywhere else).

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 4,858 times. The hash was the same with
  the swaps on and skipped (`28a8d7220ab9080e`). A deliberate mistake in the matrix check (always answering yes) was
  flagged by verify (the function is pure) for that function only. A first, weaker mistake changed only a case
  the test never produces, so it was replaced. Active swaps went from 1,912 to 1,916.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (2 of the 4 reached in play).

## Thirty-third call chain set ([chains33.cpp](chains33.cpp), [small.h](small.h))

- Adding a 16-bit value to one of several small lists (at most 6 values each), unless it is already there.
- Setting an object's handler when its name is one of two known names.
- Reading an entry's size from a file (a stored value in newer files, the gap to the next entry in older ones).
- Starting a movie's read buffer: lining it up on 16 bytes, working out how many sector groups fit and asking for a
  refill when the movie streams.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 4,921 times. The hash was the same with
  the swaps on and skipped (`2b157975a55baa2f`). A deliberate mistake in the list size limit changed the results.
  A first version had one of the two known names' addresses wrong; the on/skip compare and a trace of the
  return values caught it. Active swaps went from 1,916 to 1,920.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (2 of the 4 reached in play).

## Thirty-fourth call chain set ([chains34.cpp](chains34.cpp), [small.h](small.h))

- Finding an object's chunks of kind 5 and kind 4, and answering the data of the one asked for.
- Filling in the 16-byte command header (command number, value, length with 16 as the default). The two variants
  differ only in the mode bits they set (1 or 0); they share one helper.
- Checking whether a 6-byte name belongs to one of the 9 connected peer slots.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 4,937 times. The hash was the same with
  the swaps on and skipped (`940f2d40631057d8`). A deliberate mistake in the chunk kind check changed that function's
  results only. Active swaps went from 1,920 to 1,924.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (both header setters reached in play).

## Thirty-fifth call chain set ([chains35.cpp](chains35.cpp), [small.h](small.h))

- Resetting a table of 768 slots (48 bytes each): stopping each slot in use, stopping the owner when it is set and not
  busy, then clearing the table.
- Adding to a pair of counters: the first is kept between 0 and 999,999,999; the second only grows (also capped).
- Printing to a file through a temporary 1 KB buffer on the stack, then flushing it and copying the error flag back.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 6,524 times. The hash was the same with
  the swaps on and skipped (`377201715596ee1d`). A deliberate mistake in the counter rule changed the results.
  Active swaps went from 1,924 to 1,927.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (the slot table reset was reached in play).

## Thirty-sixth call chain set ([chains36.cpp](chains36.cpp), [small.h](small.h))

- Reserving space in a graphics command list: sending a jump past the reserved bytes and moving the write position.
- Sending one graphics command with a 24-bit address, whose command number depends on an index and a kind.
- Sending a fixed 20-command text drawing setup, with the font texture, its palette and a given address filled in.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 6,627 times. Its graphics send hook now
  mixes up to 32 sent command words, so the whole 20-command setup is compared. The hash was the same with the swaps
  on and skipped (`190c3f4ea27af8ec`). A deliberate mistake in the address command's kind rule changed that
  function's results only. Active swaps went from 1,927 to 1,930.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (all 3 reached in play).

## Thirty-seventh call chain set ([chains37.cpp](chains37.cpp), [small.h](small.h))

- A best-fit search over a heap's block list: the shortest marked block that is at least the asked size.
- Reading the 16-bit value at +28, +30 or +32 of a table entry, chosen by a kind (0, 1 or 2).
- Stepping a ring of queued items: when the queue is ready, running the current item and waking the owner, then
  moving the position on by one (wrapping round).

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 6,624 times. The hash was the same with
  the swaps on and skipped (`d85fdb7a406751a6`). A deliberate mistake in the best-fit size test was flagged by verify
  (the function is pure) for that function only. Active swaps went from 1,930 to 1,933.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (2 of the 3 reached in play).

## Thirty-eighth call chain set ([chains38.cpp](chains38.cpp), [small.h](small.h))

- Adding up a heap's used and free block lengths and storing the two totals where asked.
- Setting a level on an object that starts with the "EHF" mark: limited by the object's own limit, remembered
  globally, with the first level kept, then applied.
- Closing an entry found by its id: flushing its data first, or only marking it to close later when it is busy.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 6,601 times. The hash was the same with
  the swaps on and skipped (`43ef83f924b80b84`). A deliberate mistake (used and free totals swapped) changed the
  results. Verify did not flag it, since the totals go to memory, which verify does not compare here. Active swaps
  went from 1,933 to 1,936.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean
  (1 of the 3 reached in play).

## Thirty-ninth call chain set ([chains39.cpp](chains39.cpp), [small.h](small.h))

- Drawing formatted text in a box: the text is formatted (extra arguments wait at the top of a 3,200-byte frame),
  a 2 KB buffer is cleared, the text is converted into it and drawn. One form takes the box in whole pixels and
  turns it into 1/64 units, the other takes 1/64 units already.
- Adding experience: unless the level is already 99, the amount is added and the level goes up while the total
  reaches the next level's need; the answer is how many levels were gained.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 6,551 times. Its level-need hook answers a
  growing need (8 times the level squared), so the level-up loop always ends. The hash was the same with the swaps on
  and skipped (`f3ab30e949e61fc8`). A deliberate mistake in the level-up test changed the results. Active swaps went
  from 1,936 to 1,939.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  None of the 3 is reached in that replay, so they are marked done rather than verified.

## Fortieth call chain set ([chains40.cpp](chains40.cpp), [small.h](small.h))

- Telling whether a card id is one of nine particular cards.
- Reserving room for 10-byte vertices in a graphics list, copying them there and moving each by an offset.
- Clearing a 616-byte copy and, when the table is ready (state 30), copying each of its 68-byte records into it.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 6,626 times. The hash was the same with
  the swaps on and skipped (`da240c6684605fa0`). A deliberate mistake (one card id left out) was flagged by verify for
  the card check only. Active swaps went from 1,939 to 1,942.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  None of the 3 is reached in that replay, so they are marked done rather than verified.

## Forty-first call chain set ([chains41.cpp](chains41.cpp), [small.h](small.h))

- Two more checks against fixed sets of nine card ids (one answers 1 on a match, the other 0), sharing one helper.
- A scene pass for kind 5 only: a small description is built on the stack (two pointers and a 3-byte colour from a
  fixed place), the pass is prepared for a target and run with scale 1.0. Any other kind answers 0.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 6,645 times. The hash was the same with
  the swaps on and skipped (`413e8046b76e0546`). A deliberate mistake (one card id changed) was flagged by verify
  for that check only. Active swaps went from 1,942 to 1,945.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  None of the 3 is reached in that replay, so they are marked done rather than verified.

## Forty-second call chain set ([chains42.cpp](chains42.cpp), [small.h](small.h))

- Another check against a fixed set of nine card ids.
- Removing an entry from a list of 260-byte entries: the first one whose first word matches is covered by moving
  the later entries down, and the count goes down by one (also when nothing matched).
- A two-mode setup on a handle: mode 0 looks it up, binds it as kind 2 and starts it with 2; mode 1 binds the handle
  itself as kind 6 and starts it with 0; other modes give back the handle.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 6,633 times. The hash was the same with
  the swaps on and skipped (`4724edc9e4faa4f9`). A deliberate mistake (one card id changed) was flagged by verify
  for that check only. Active swaps went from 1,945 to 1,948.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  None of the 3 is reached in that replay, so they are marked done rather than verified.

## Forty-third call chain set ([chains43.cpp](chains43.cpp), [small.h](small.h))

- Copying three values of a table into a caller's buffer: the first three words for 0, the 16-bit values at
  +28/+30/+32 for 1, and those of a later entry (8 bytes apart) for any other number.
- Freeing each of four held blocks that is set back to its pool and clearing it.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,953 times. The hash was the same with
  the swaps on and skipped (`64e47c07d04a1b7c`). A deliberate mistake in the 16-bit offsets changed that
  function's results only. Active swaps went from 1,948 to 1,950.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  The block freeing is reached in play (verified); the table copy is not (done).

## Forty-fourth call chain set ([chains44.cpp](chains44.cpp), [small.h](small.h))

- Building a small request for kinds 1, 2 and 5: an object's word at +16 and two fixed bytes, sent on; other
  kinds do nothing. Returns 0.
- Scaling two values by 10/58 (86 when negative) and passing them on with a base value that has bit 20 cleared.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,913 times. The hash was the same with
  the swaps on and skipped (`bbf5829d35e348c8`). A deliberate mistake in the negative-value case changed that
  function's results only (the verify run did not flag it, because it only changes a value passed to another
  function). Active swaps went from 1,950 to 1,952.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  The scaling is reached in play (verified); the request is not (done).

## Forty-fifth call chain set ([chains45.cpp](chains45.cpp), [small.h](small.h))

- Finding an entry's data inside a pack file: 0 when the pack is missing or invalid or the entry is not there,
  else the data's address, with its size written out when asked.
- Posting a network entry's message: only in network state 11 and when the entry (164 bytes each) is in state 2,
  50 bytes go into a cleared 128-byte message buffer and are sent on; returns 1, else 0.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,901 times. The first run showed a
  difference: the original leaves 11 in a spare register when the network is not ready; that was fixed. After the
  fix the hash was the same with the swaps on and skipped (`543973dd1e40016f`). A deliberate mistake in the
  written size changed the results. Active swaps went from 1,952 to 1,954.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  The pack lookup is reached in play (verified); the network post is not (done).

## Forty-sixth call chain set ([chains46.cpp](chains46.cpp), [small.h](small.h))

- A binary search in a fixed, sorted table of 111 six-byte entries (key byte, flags byte, 16-bit value): returns the
  value and the low four flag bits, or -1 when the key is not there.
- Setting the drawing scissor and region: remembers the rectangle and, when sending is on, sends the four GPU
  commands for it (0xD4/0xD5 scissor, 0x15/0x16 region).

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,958 times. The hash was the same with
  the swaps on and skipped (`dca8e3c34e5780da`). A deliberate mistake in the returned value changed the results, and
  the verify run flagged the search only (3,222 times). (A first mistake in flag bit 3 was not seen: the table's
  flags all fit in three bits.) Active swaps went from 1,954 to 1,956.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Both are reached in play (verified).

## Forty-seventh call chain set ([chains47.cpp](chains47.cpp), [small.h](small.h))

- Whether a character is an upper-case letter: A-Z, the Latin-1 capitals 0xC0-0xDE and the even code points of
  Latin Extended-A (256-383).
- Whether a character is a lower-case letter: a-z, the Latin-1 small letters 0xE0-0xFF and the odd code points of
  Latin Extended-A.
- Both share one letter test that leaves the scratch registers as the game does.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,908 times. The hash was the same with
  the swaps on and skipped (`b67048492b82bb7b`). A deliberate mistake in the lower-case Latin-1 range changed the
  results and was flagged by verify for that function only (14 times). Active swaps went from 1,956 to 1,958.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Neither is reached in play (done).

## Forty-eighth call chain set ([chains48.cpp](chains48.cpp), [small.h](small.h))

- Finishing a text box: reads its state, resets it and clears its flag when there is one, sends its text on and
  returns 1 (none), 3, 4 or 5 depending on the state.
- The start-up of the game's systems: starts five start-up scripts, clears the 0x107B8-byte system state, resets the
  sound channels, makes a 16 KB heap, runs the other start-up steps, stores their results and sets the save
  defaults.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,986 times. The hash was the same with
  the swaps on and skipped (`5e389b3a1daf5eb0`). A deliberate mistake in the text box result changed the results
  (the verify run did not flag it). Active swaps went from 1,958 to 1,960.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Both are reached in play (verified).

## Forty-ninth call chain set ([chains49.cpp](chains49.cpp), [small.h](small.h))

- Removing a network entry: clears it, moves the later entries (up to the spare ninth) one place down, clears the
  spare and lowers the entry count.
- A binary search in a fixed, sorted table of 101 six-byte entries keyed by 16-bit codes: when found, copies two
  bytes out, puts the low four bits of a third into the output's third byte and returns 1, else 0.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,996 times. The hash was the same with
  the swaps on, skipped and verified (`32508e72e7e9aa2f`). The search reads its output's third byte before writing
  it, so it declares those three bytes for verify (with no declared memory the verify run read the byte the
  original had already written). A deliberate mistake in the low four bits changed the results and was flagged by
  verify for the search only (5,051 times). Active swaps went from 1,960 to 1,962.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Neither is reached in play (done).

## Fiftieth call chain set ([chains50.cpp](chains50.cpp), [small.h](small.h))

- Building a panel: with a current layer and bit 3 of the context flags set, finds the node, takes its first child,
  attaches it to the layer, sizes it 23 x 11 cells and sets two cell ranges.
- Drawing a text line: copies the four default colours, builds the draw colours, saves the text mode, sets the font,
  spacing, no width limit and alignment, draws at (x, y) scaled by 64 with the width left to the 480-pixel screen
  edge, then restores the mode.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,988 times, with every call they make
  caught and recorded with all of its arguments. The hash was the same with the swaps on, skipped and verified
  (`4cac13da16aa423a`). A deliberate mistake in one cell range changed the hash for the panel only. Active swaps
  went from 1,962 to 1,964.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Neither is reached in play (done).

## Fifty-first call chain set ([chains51.cpp](chains51.cpp), [small.h](small.h))

- A request for kind 5 only: copies a three-byte header to the stack, asks for two results through a pair of
  pointers to stack words, prepares, builds a message from the two results and sends it (returns 2, else 0).
- A binary search in a sorted table of ids (count at +14, entry list at +8), comparing entries without their top bit;
  returns the address of the matching slot or 0. Like the original, it starts with the upper bound at the count and
  stops once the lower bound reaches the middle, so the first slot is never matched.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,991 times, with random sorted tables and
  every call the request makes caught. The hash was the same with the swaps on, skipped and verified
  (`2efa18da90f1308d`). A deliberate mistake in the search's lower bound was flagged by verify 461 times (and,
  run without verify, crashed the game, since the search is used in play). Active swaps went from 1,964 to 1,966.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  The search is reached in play (verified); the request is not (done).

## Fifty-second call chain set ([chains52.cpp](chains52.cpp), [small.h](small.h))

- Drawing a count badge: for a positive count, attaches the node to the first badge layer with its frame sprite,
  then finds the child, attaches it to the second layer and picks the sprite for the count (clamped to 1..12).
- Resetting the screen state block (92 bytes): 480 x 272 for both the screen and the scissor size, a flag of 1,
  the values 50000 and 10000 and four 16s; everything else 0.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,911 times. The hash was the same with
  the swaps on and skipped (`d69979940200da56`). Under verify the reset declares its 92 bytes, so verify runs it
  several times and its fill call is caught more often, which changes the plugin hash; verify itself reported no
  mismatch. A deliberate mistake (one default value and the count sprite) changed the hash for both and was flagged
  by verify for the reset 9,912 times. Active swaps went from 1,966 to 1,968.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  The reset is reached in play (verified); the badge is not (done).

## Fifty-third call chain set ([chains53.cpp](chains53.cpp), [small.h](small.h))

- Reading a flag: gets the record and returns bit 5, 6 or 7 of its second byte (for 0, 1, 2) or bit 0 of its third
  byte (for 3); anything else gives 0.
- A check for ten fixed card ids: 1 for 5509 to 5517 and for 4893, else 0.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,991 times, with ids around the edges of
  the list. The hash was the same with the swaps on, skipped and verified (`94a05eda09c5ac7e`). A deliberate mistake
  in both changed the hash for both and was flagged by verify 383 times for the id check. Active swaps went from
  1,968 to 1,970.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Neither is reached in play (done).

## Fifty-fourth call chain set ([chains54.cpp](chains54.cpp), [small.h](small.h))

- Two more fixed card id lists, each of ten ids, sharing one small "is it in the list" helper: 5645 to 5647, 5296,
  5295, 5291, 5286, 5284, 5195 and 5182; and 6752 to 6757 with 6658 to 6661.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,908 times, with ids on and right next to
  the list entries. The hash was the same with the swaps on, skipped and verified (`d8ba0ac22b8b2460`). A deliberate
  mistake in one id of each list changed the hash for both and was flagged by verify 661 and 1,063 times. Active
  swaps went from 1,970 to 1,972.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Neither is reached in play (done).

## Fifty-fifth call chain set ([chains55.cpp](chains55.cpp), [small.h](small.h))

- One more fixed card id list of ten: 6207, 6186 to 6188, 6175, 5239, 4678, 4392, 4068 and 4069.
- Setting a node's horizontal span: when the start is left of both the end and the 480-pixel screen edge, clamps the
  start to 0 and the end to 480, sizes the node to the width and places it at (start, y).

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,908 times, with spans from off the left
  edge to past the right edge. The hash was the same with the swaps on, skipped and verified (`1f4d30be379a2222`). A
  deliberate mistake in both changed the hash for both and was flagged by verify 959 times for the id list. Active
  swaps went from 1,972 to 1,974.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Neither is reached in play (done).

## Fifty-sixth call chain set ([chains56.cpp](chains56.cpp), [small.h](small.h))

- Sending a network entry's message: like the post in the forty-fifth set, but copies the 50 bytes from src+4 and
  also stores the 16-bit tag at src into the message buffer before sending.

Checked:
- The direct-call plugin made 20,000 random calls, with the network state and the entry state chosen at random and
  every call it makes caught. The hash was the same with the swap on, skipped and verified (`d1f19b5a79795697`). A
  deliberate mistake in the copy length changed the hash. Active swaps went from 1,974 to 1,975.
- A full replay gave 15 of 15 identical screenshots with the swap on and skipped, and a long verify replay was clean.
  Not reached in play (done).

## Fifty-seventh call chain set ([chains57.cpp](chains57.cpp), [small.h](small.h))

- Freeing stream buffers: walks the chain of stream blocks at ctx+604 (next, count, first stream; 92 bytes each)
  and frees, through ctx, the buffer at +16 of each stream whose flags at +12 have bit 0x80, then clears it.
- A deck recipe's name: when "RCPnnn.ydc" exists in the archive, opens "recipe_name_x.bin" with x replaced by the
  language letter from "jegfis" and returns its entry for the id; else 0.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,992 times, with random stream chains and
  the file opener answering from the file name it is given. The hash was the same with the swaps on, skipped and
  verified (`43d218ad15d947d6`). A deliberate mistake in each changed the hash. Active swaps went from 1,975 to 1,977.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  The recipe name is reached in play (verified); the stream cleanup is not (done).

## Fifty-eighth call chain set ([chains58.cpp](chains58.cpp), [small.h](small.h))

- Writing a number as 16-bit text: digits lowest first, padded with '0' to a width, ended with 0, then reversed;
  returns the length. The game takes each digit as the remainder by 15 (10 to 14 become a given letter plus the
  remainder) while stepping the value down by tens; the swap keeps that exactly.

Checked:
- The direct-call plugin made 20,000 random calls with small, negative and large values and random widths. The hash
  was the same with the swap on, skipped and verified (`c87080c9e5fa3ada`). A deliberate mistake (remainder by 16)
  changed the hash. Active swaps went from 1,977 to 1,978.
- A full replay gave 15 of 15 identical screenshots with the swap on and skipped, and a long verify replay was clean.
  Not reached in play (done).

## Fifty-ninth call chain set ([chains59.cpp](chains59.cpp), [small.h](small.h))

- Two siblings that close the current display list at base + sync - 8, open one on the current layer, run a step on
  it (0883599C, or 08835918 with the word at 0x08903984), close that, reopen the layer's list with its size kept on the
  stack, make it the base and send it to the graphics chip as kind 2. They share one template.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,908 times, with every display list call
  caught and the opener filling in the size slot. The hash was the same with the swaps on, skipped and verified
  (`68faee0d05db072c`). A deliberate mistake (base - 4, kind 3) changed the hash for both. Active swaps went from
  1,978 to 1,980.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Neither is reached in play (done).

## Sixtieth call chain set ([chains60.cpp](chains60.cpp), [small.h](small.h))

- A third display list run like the fifty-ninth set, with 08834DF0(list, a, b) as the step and a 48-byte frame.
- Growth progress: reads the system save's level (+80) and points (+84); the next level's total is 0883D768(level+1).
  Kind 0 gives the points, 1 the next total, 2 the points still needed (0 when the next total is 0), others 0.

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,931 times, with every call they make
  caught and kinds 0 to 4. The hash was the same with the swaps on, skipped and verified (`c9a95e1a8cc6b090`). A
  deliberate mistake in each changed the hash for both. Active swaps went from 1,980 to 1,982.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Neither is reached in play (done).

## Sixty-first call chain set ([chains61.cpp](chains61.cpp), [small.h](small.h))

- A fourth display list run like the fifty-ninth set: the opened list goes through 0883599C and then
  0883967C(that, a, b, c, d, e), with the last two in r8 and r9.
- Taking an entry out of a ring list (next at +0, previous at +4) by its 16-bit id at +30: clears its +8 word,
  releases it through 08832794 when +16 is set, unlinks it and returns the new head (0 when it was alone; the head
  unchanged when no entry matches).

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,930 times, with rings of 1 to 4 entries
  and every call they make caught. The hash was the same with the swaps on, skipped and verified
  (`d7be0b6f69f5d54d`). A deliberate mistake in each changed the hash for both. Active swaps went from 1,982 to 1,984.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  The ring removal is reached in play (verified); the list run is not (done).

## Sixty-second call chain set ([chains62.cpp](chains62.cpp), [small.h](small.h))

- A fifth display list run, the same as the sixty-first set's with 088398A8 as the step.
- A duelist's short value from the game state (0883F4EC): side 0 uses the entries at +288 and +1080, side 1 at +684
  and +1476. When the first entry's count is below 2 the answer is its value at +8; otherwise, in a tag duel (byte
  +282 is 2), the partner's entry is tried the same way; anything else gives 4. Register r1 keeps the last "below 2"
  test, as in the original (the first test run caught it).

Checked:
- The direct-call plugin made 20,000 random calls, each function at least 9,890 times, with random counts, values
  and tag flags in a fake game state and every call they make caught. The hash was the same with the swaps on,
  skipped and verified (`d79773fc35b0899a`). A deliberate mistake in each changed the hash for both. Active swaps
  went from 1,984 to 1,986.
- A full replay gave 15 of 15 identical screenshots with the swaps on and skipped, and a long verify replay was clean.
  Neither is reached in play (done).
