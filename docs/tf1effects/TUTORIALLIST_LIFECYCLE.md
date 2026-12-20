# EU tutorial list: lifecycle and file-loading helpers

Source: `decomp/libtutoriallist/lifecycle.cpp` (EU ULES-00600 v1.01, `libtutoriallist` base `0x08EFCA00`; the module is also
loaded at `0x08EEB400`, so every address below is module-relative in the code). Callees outside the module are identified
by their import NID (`decomp/common/ehsys.h`); their game-level meaning is claimed only where the name says so.

| Address | Swap | Behaviour |
|---|---|---|
| `08EFCA00` | `ModuleStart` | Returns 0. |
| `08EFCA08` | `Start` (export `TutorialListStart`) | Clears the 0xB8-byte list state; when its argument is zero opens the memory handle (2, size 0x200000) and the heap, otherwise stores the supplied heap; prepares the key tables, waits for pending loads, starts the sound scene, sets UI flags 4 and 2, text flags, and flags 1 and 8 depending on the language. |
| `08EFCC80` | `Shutdown` | Releases the file buffer; when `Start` opened a handle (positive), releases it with its info word. Returns 1. |
| `08EFCCC8` | `GetSelectedEntry` | The list's selected halfword, or -1 when the "no selection" bit (0x10) of the state's flag byte is set. |
| `08EFE50C` | `PrepareTables` | Clears the load-flag byte, marks it idle (bit 0) and sorts the four-entry key table with `CompareKeys`. |
| `08EFE618` | `ReleaseFileBuffer` | Tail-calls `FreeFileBuffer`. |
| `08EFE620` | `FreeFileBuffer` | Frees the loaded file buffer when it exists and clears its pointer. |
| `08EFE658` | `StartFileLoad` | Asks for the file size, allocates the buffer and starts the asynchronous read from device 3. |
| `08EFE7F4` | `OnFileLoaded` | Counts finished loads in bits 1..7 of the load-flag byte and resumes the idle state. |
| `08EFE884` | `CompareKeys` | Difference of the two leading halfwords (unsigned), as the sort comparator. |

Scratch-register writes only reproduce residue the originals leave behind; they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/tutoriallist_lifecycle/native_driver.cpp decomp/libtutoriallist/lifecycle.cpp -o /tmp/tut_lifecycle.so
python3 tools/test/tf1effects/tutoriallist_lifecycle/native_differential.py --prx /private/local/libtutoriallist.prx --library /tmp/tut_lifecycle.so
```

Oracle: EU `libtutoriallist.prx` SHA256 `166c6bcbf5e26d2eae459714a9a6184e1abd16df1fdfd31f976347c931c07047`; original
instructions under Unicorn, random and edge-value registers and guest memory, two module bases, 8,192 comparisons per
root; every callee (import or module-local) is a controlled double, all registers and HI/LO are compared at each callee
boundary and at exit together with the module data region, and every instruction offset of each root is visited. Repeated
with undefined-behavior trap instrumentation; a deliberately changed return value was detected. The shared oracle takes the
expected PRX hash as an optional argument (default unchanged). No runtime parity is claimed: the Windows session gate was not run.
