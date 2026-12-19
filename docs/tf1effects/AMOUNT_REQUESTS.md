# EU protocol 24/25 amount requests

This contribution replaces two complete real entrypoints, not effect callbacks
inferred from registration. The protocol numbers name observable wire forms;
no damage/recovery interpretation is required by these contracts.

| EU entry | Module offset | Original size | Replacement |
| --- | --- | --- | --- |
| 09F28CB4 | BD4B4 | 308 bytes / 77 instructions | RequestAmount25 |
| 09F299CC | BE1CC | 236 bytes / 59 instructions | RequestAmount24 |

Base EU ULES-00600: `09E6B800`. Plain `libduel_eng` registrations cover relocated
copies. Calls use named module offsets and the exact relocated return sites.
The original bodies remain available. Neither swap declares purity or writable
regions: their native queue, notifications and policy callees have side effects.
They therefore do not acquire automatic runtime parity from VERIFY mode.

## RequestAmount25

Arguments are full owner, full amount, optional-check flag and card parameter.
The fourth argument's general provenance is unresolved; it is not assumed to be
a physical card key or a source-card identity. The paired caller passes4694.

Zero amount returns 0 without provider calls. If the optional flag is nonzero,
query `(owner,11,6149)` first. Then independently query `(owner,11,6224)` and
`(owner,11,6662)`. Each nonzero result, including signed negatives, rejects with 0
and prevents later calls. If all applicable queries return zero, count card 6340
with `(owner,6340,FFFFFFFF)`; a nonzero count also rejects with 0. The order and
fresh full owner argument at each boundary are observable.

Acceptance compares the amount as signed 32-bit against 65536. Positive amounts
at or above that bound become 65535. Negative words retain their full value in
saved state and contribute only their low halfword to the packet. Header 25
sets bit15 for **any full nonzero owner**, unlike the low owner bit stored in the
notification. Queue receives `(header,low16(amount),0,0)`.

After queue submission, r2 becomes 5531. If the original card parameter differs
from 5531, call the original opposite-slot helper with the original full owner
and live residual arguments. Otherwise skip it. Both paths construct the live
stack notification described below and call notification 16. The wrapper returns 1
regardless of queue/helper/notification results. Queue suppression does not
cancel these later effects.

## RequestAmount24

Arguments used directly are full owner and amount. Zero amount makes no calls
and preserves **incoming r2**. This differs deliberately from RequestAmount25.

For nonzero amount, seed r2=1 and compute `1-owner` with 32-bit wrap. Count card 4694
using that full opposite word and FFFFFFFF as position. Any nonzero result calls
the original signed-owner protocol 30 producer with `(opposite,4694)`, then calls
RequestAmount25 with `(originalOwner,originalAmount,1,4694)`. Preserve the exact
delegated result and do not saturate the original amount before delegation.

A zero count applies the same signed bound, then queues protocol 24 with
`(header,low16(amount),4,0)`. Construct notification 17 from the live stack.
Finally call the original card-policy helper with `(originalOwner,5197,1)` and
its live residual fourth argument. Preserve its full result; do not convert it
to a boolean or assume success. The policy call still runs after a suppressed
queue or notification.

## Guest frame and payload lifetime

Both roots reserve 32 bytes. They save s0/s1/s2 at offsets 0/4/8 and RA at 12;
offset 28 is a four-byte notification local, not the saved return address.
`CallbackFrame` now accepts an explicit return-save offset while keeping the
previous final-word default. Incoming saved registers and RA are restored from
guest memory; guest callees may observe the actual saved copies.

The payload is a halfword amount, one byte containing owner bit0 plus unknown
bits1..7, and one unknown byte. Only the halfword and bit0 are replaced. Unknown
bits and the final byte remain stack residue, including mutations by queue or
the optional slot helper. Read them **after** those calls. Zero initialization
would change the original message. The whole four-byte word reaches notification.
Typed layouts and static assertions document the widths and offsets. All host
pointers stay internal; no host address is forwarded to the engine.

At observable callee boundaries the implementation preserves all live argument,
saved and scratch registers, including r2/r3, r1 comparison residue, HI/LO and
native return sites. After calls, later arguments are rebuilt only where the
native root does so. Callee clobbers are retained. The register-level host
comparison checks this stronger contract, not merely the nominal return.

## Reproduction and bounded evidence

Build the standalone adapter from the repository root:

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing \
  -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/amount_requests/native_driver.cpp \
  decomp/libduel_eng/amount_requests.cpp -o /tmp/amount-requests.so
python3 tools/test/tf1effects/amount_requests/native_differential.py \
  --prx /private/local/libduel_eng.prx --library /tmp/amount-requests.so
```

The oracle requires the known EU PRX SHA256
`6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`.
It reads instructions locally; neither the test nor this document embeds game
bytes. Dependencies are Unicorn and the existing shared caller harness.

The deterministic normal run passed 1,680 cases per root, 3,360 total, covering
both module bases, owners0/1/2/FFFFFFFF, seven amount boundaries including zero,
65535/65536, signed extrema and FFFFFFFF, optional flag states, three adjacent
card parameters and rejection prefixes. Every one of the 136 root instruction
offsets was visited. Comparisons include all GPR/HI/LO, complete external call
traces with before-call stack snapshots, and final declared stack memory.
Providers independently clobber caller-saved registers and mutate payload bytes.

Repeat with `-O1 -fsanitize=undefined -fsanitize-undefined-trap-on-error` for the
undefined-behavior trap run. `--native-delegate` runs the original RequestAmount25
body as the real dependency of RequestAmount24, with its provider boundaries
still controlled. Dependency coverage is printed separately and may be partial.
Neither mode executes the real field-effect predicates, queue completion,
notification dispatch, slot effects or policy graph. Controlled results prove
the bounded caller contract. They do not prove complete duel semantics.

Private source provenance is retained by exact root, original instruction range,
generated source locator and hashes. The local generated policy helper 09F24668
has a branch condition that differs from raw original EU instructions; the
original instructions are authoritative. The policy boundary here is controlled,
so no generated helper body is used as an oracle or silently corrected by this
swap contribution.

Runtime/build gates and publication status must be recorded separately before
submission. No gameplay reach, runtime comparison or official session PASS is
claimed by these standalone tests. The module and private knowledge integration
remain incomplete.


### Executed local checks

The undefined-behavior trap build passed the same 3,360 cases. The native-delegate
run passed 1,680 protocol 24-root comparisons: all 59 root instructions, plus 67 of 77
instructions in the original protocol 25 dependency. Its missing offsets were
24/28/48/4C/68/6C/84/88/A0/A4(hex), covering rejection/optional-skip paths not
selected by this dependency fixture. The separate controlled root test visited
all 77 instructions. This is coverage across distinct fixtures, not a claim that
the native dependency graph was exhaustively tested.

Strict host and MinGW object compilation passed. The full Linux/MinGW mirror
build also passed using the real current upstream headers and toolchain. The
official static scanner found 2,975 valid swaps in the tree and 55 absent from the
current site: 53 already in PR240 and exactly these two local additions. That
scanner count is not a new function count of 55 for this contribution.


### Compatibility replay with the pair enabled

The complete MinGW/Wine build was replayed in the plain game with 55 then-new
swaps enabled (the 53 from PR240 plus this pair), using 145 acknowledged ordinary
input/read commands. All frames matched the prior checkpoint, all 14 BMP captures
were byte-identical, and normal quit was acknowledged at frame 7564. No mods,
reported MISMATCH or crash were present, and the three original save hashes were
unchanged. The run binary SHA256 was
`8fc528c0c0fd0985f7cd621f6f9e1cb1e120a48591ea1af9393b62d98f4e790a`.

Seven pre-existing swaps were reached; neither new request root was reached.
Only the existing locator was eligible for pure/r2 comparison. Thus this replay
is a compatibility checkpoint, not runtime verification of these two functions.
The official `check --session sessao_20261217_115244` attempt could not build
because `C:\msys64` was unavailable. The separate Linux compatibility build and
replay do not turn that official gate into a PASS.

Changing the shared frame template required cumulative regressions. Fresh
all-register original-instruction checks passed 81,920 prior related-callback
cases,49,152 queue-step cases and81,920 command-producer cases. An attempted
whole-library byte-identity shortcut did not match after the template signature
change; it was not treated as semantic evidence. These fresh behavior checks
superseded that shortcut.

## Following the amount through the two entries

| Input or branch | Protocol 0x24 | Protocol 0x25 |
| --- | --- | --- |
| Zero amount | Preserve incoming r2 | Return zero |
| Positive amount 65536 on the direct path | Submit 65535 | Submit 65535 if admitted |
| Amount 0x80000001 on the direct path | Submit low half 1 | Submit low half 1 if admitted |
| Final result on the direct path | Card 5197 policy result | 1 after notification |

The bound is a signed comparison. The last example survives it as a negative
word before truncation. When card 4694 redirects 0x24, command 30 runs first
and the delegated 0x25 entry receives the unbounded amount. The notification
uses the live stack bytes after the preceding calls. Only the low owner bit
and amount are replaced.
