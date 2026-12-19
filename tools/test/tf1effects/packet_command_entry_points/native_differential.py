"""Six EU packet-command wrappers and one leaf predicate against original instruction words.

Arguments, player records, globals and the slot a wrapper reads are random guest memory steered to both
sides of every test; the packet queue is a controlled callee entered at most once, compared (registers,
HI/LO, memory) at the boundary and at exit. No original bytes are embedded here.
"""

import argparse, random, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "common"))
from mips_caller import CallerOracle, STOP
from unicorn.mips_const import UC_CPU_MIPS32_24KF

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--prx", required=True)
p.add_argument("--library", required=True)
p.add_argument("--cases", type=int, default=4096)
p.add_argument("--only", type=lambda v: int(v, 0))
a = p.parse_args()
T = 0x9E6B800
TABLE, RECORDS, BLOCK, GLOBALS = 0x10C000, 0x10E4EC, 0x113000, 0x111C00
SP = 0x08810000
ENQUEUE = 0x9F38F00 - T
EDGE = [0, 1, 2, 0x1F, 0x20, 0x3FF, 0x400, 0xFFFF, 0x10000, 0x80000000, 0xFFFFFFFF]
ROOTS = [
    (0x9F2FC0C, 80, "pack41", set()),
    (0x9F2F940, 68, "slotptr", set()),
    (0x9F2FE5C, 96, "zone13", {RECORDS}),
    (0x9F289CC, 68, "idtable", {RECORDS}),
    (0x9F2BD98, 96, "word10", {RECORDS + 0x10}),
    (0x9F2DBE0, 116, "slot35", {RECORDS}),
    (0x9F5BC74, 84, "bias", {GLOBALS + 0x7C, GLOBALS + 0x60, TABLE + 0x88, TABLE + 0x9D0}),
]
for root, size, kind, targets in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    callee = {ENQUEUE} if kind != "bias" else set()
    o = CallerOracle(a.prx, a.library, (root, size), callee, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xF1000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [EDGE[(case // 3 + 3 * j) % len(EDGE)] for j in range(8)]
            table = bytearray(rng.randbytes(0x1000))
            glob = bytearray(rng.randbytes(0x100))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x100))
            if kind == "slotptr":
                state[5] = base + BLOCK + rng.randrange(0, 0x80, 2)
            elif kind == "idtable":
                state[6] = rng.randrange(0, 0x400)
            elif kind == "word10":
                if rng.random() < 0.5:
                    records[0x10:0x14] = bytes(4)
                if rng.random() < 0.5:
                    records[0xFAC + 0x10:0xFAC + 0x14] = bytes(4)
            elif kind == "slot35":
                state[5] = rng.randrange(0, 12)
                for pl in (0, 1):
                    for s in range(12):
                        if rng.random() < 0.4:
                            at = pl * 0xFAC + 0x30 + s * 20
                            records[at:at + 2] = (int.from_bytes(records[at:at + 2], "little") & 0xE000).to_bytes(2, "little")
            elif kind == "bias":
                if rng.random() < 0.5:
                    glob[0x7C:0x80] = bytes(4)
                glob[0x60:0x64] = rng.choice([0, 1, 2, rng.getrandbits(8)]).to_bytes(4, "little")
                for k in range(4):
                    if rng.random() < 0.5:
                        table[0x88 + 4 * k:0x8C + 4 * k] = rng.choice([2, 0, 1, 3]).to_bytes(4, "little")
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n == 0, "each callee runs at most once"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
