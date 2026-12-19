"""EU card class gate (09E6EF5C) against original instruction words.

The per-id halfwords, the first step's result and the flags step's result are steered
to both sides of every comparison; both native callees are controlled doubles entered
at most once, compared (registers, HI/LO, memory) at the boundary and at exit. No
original bytes are embedded here.
"""

import argparse, random, struct, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "common"))
from mips_caller import CallerOracle, STOP
from unicorn.mips_const import UC_CPU_MIPS32_24KF

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--prx", required=True)
p.add_argument("--library", required=True)
p.add_argument("--cases", type=int, default=4096)
a = p.parse_args()
T = 0x9E6B800
RECORDS = 0x10E4EC
SP = 0x08810000
M = 0xFFFFFFFF
UID_STEP, FLAGS_STEP = 0x9F55818 - T, 0x9E8EDF4 - T
IDS = [6959, 6958, 6534, 6533, 5929, 5925, 5868, 5000, 4999, 4998, 0x1864, 100, 0, 0x1FFF]
root, size = 0x9E6EF5C - T, 332
o = CallerOracle(a.prx, a.library, (root, size), {UID_STEP, FLAGS_STEP}, {RECORDS}, native={}, cpu_model=UC_CPU_MIPS32_24KF)
for base in (0x09E6B800, 0x09000000):
    for case in range(a.cases):
        rng = random.Random(0xE0000000 + case)
        state = [rng.getrandbits(32) for _ in range(34)]
        state[0], state[29], state[31] = 0, SP, STOP
        slot = rng.randrange(0, 64)
        state[5] = slot
        state[6] = rng.choice([0, 1, 2, rng.getrandbits(32)])
        records = bytearray(rng.randbytes(0x2400))
        cid = rng.choice(IDS) if rng.random() < 0.8 else rng.getrandbits(16)
        at = 0x1F6C + slot * 4
        records[at:at + 2] = struct.pack("<H", (cid & 0x1FFF) | (rng.getrandbits(3) << 13))
        regions = [(SP - 128, rng.randbytes(160)), (base + RECORDS, bytes(records))]

        def controlled(oracle, off, before):
            n = oracle.counts.get(off, 0)
            oracle.counts[off] = n + 1
            assert n == 0, "each callee runs at most once"
            out = before[:]
            for r in (1, 3, 8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 32, 33):
                out[r] = oracle.rng.getrandbits(32)
            if off == UID_STEP:
                out[2] = oracle.rng.choice([0, 4, 5, 6, 7, 8, M, 0x80000000, oracle.rng.getrandbits(32)])
            else:
                out[2] = oracle.rng.choice([0, 16, 64, 80, M, oracle.rng.getrandbits(32)])
            return out

        o.compare(base, case, state, regions, controlled)
print(hex(root + T), a.cases * 2, "card class gate comparisons PASS", flush=True)
o.require_coverage()
