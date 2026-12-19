"""EU life-point amount gate (09E77954) against original instruction words.

Both players' life points and the amounts returned by the native query are steered to
every ordering; the native callee is a controlled double entered at most twice (once
per query), compared (registers, HI/LO, memory) at each boundary and at exit. No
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
RECORDS, BLOCK = 0x10E4EC, 0x113000
SP = 0x08810000
M = 0xFFFFFFFF
QUERY = 0x9E71684 - T
root, size = 0x9E77954 - T, 352
o = CallerOracle(a.prx, a.library, (root, size), {QUERY}, {RECORDS}, native={}, cpu_model=UC_CPU_MIPS32_24KF)
for base in (0x09E6B800, 0x09000000):
    for case in range(a.cases):
        rng = random.Random(0xD0000000 + case)
        state = [rng.getrandbits(32) for _ in range(34)]
        state[0], state[29], state[31] = 0, SP, STOP
        records = bytearray(rng.randbytes(0x2000))
        life = [rng.choice([0, 100, 1500, 1499, 4000, 8000, rng.randrange(0, 12000), M, 0x80000000]) for _ in range(2)]
        for pl in (0, 1):
            records[pl * 0xFAC:pl * 0xFAC + 4] = struct.pack("<I", life[pl])
        block = bytearray(rng.randbytes(0x40))
        block[2] = rng.getrandbits(8)
        state[4] = base + BLOCK
        regions = [(SP - 128, rng.randbytes(160)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block))]

        def controlled(oracle, off, before):
            n = oracle.counts.get(off, 0)
            oracle.counts[off] = n + 1
            assert n < 2, "the query runs at most twice"
            out = before[:]
            for r in (1, *range(2, 4), 8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 32, 33):
                out[r] = oracle.rng.getrandbits(32)
            anchor = oracle.rng.choice(life + [1500, 0])
            amount = oracle.rng.choice([-1, M, 0, anchor - 1, anchor, anchor + 1, 1499, 1500, 1501, oracle.rng.randrange(0, 12000)]) & M
            oracle.write(before[5] & M, struct.pack("<I", amount))
            oracle.write(before[6] & M, struct.pack("<I", oracle.rng.getrandbits(32)))
            return out

        o.compare(base, case, state, regions, controlled)
print(hex(root + T), a.cases * 2, "life point amount gate comparisons PASS", flush=True)
o.require_coverage()
