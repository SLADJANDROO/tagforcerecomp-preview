"""Ten small EU step chains and guards against original instruction words.

Arguments, player records, override words, state words and the memory each helper reads are random guest
memory steered to both sides of every test; native callees are controlled doubles entered at most once,
compared (registers, HI/LO, memory) at the boundary and at exit. No original bytes are embedded here.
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
OV = {TABLE + 0x5A0, TABLE + 0x5BC, TABLE + 0x66E}
# (root, bytes, callees (absolute), relocated targets, kind)
ZERO_OR_RANDOM = {0x9F55A98, 0x9F28B88, 0x9F465C0}
ROOTS = [
    (0x9F2B9A8, 92, {0x9F42E1C, 0x9F2B0E0}, set(), "plain"),
    (0x9F2BA04, 92, {0x9F42E1C, 0x9F2B0E0}, set(), "plain"),
    (0x9F4730C, 80, set(), set(), "ids"),
    (0x9F27520, 64, {0x9F4C704, 0x9F2BE58}, {0x110444}, "sync"),
    (0x9E8DBF4, 72, {0x9F55A98, 0x9E8DB14}, set(), "steer"),
    (0x9F2F040, 76, {0x9F42E1C, 0x9F2E9CC}, set(), "plain"),
    (0x9F2F08C, 76, {0x9F42E1C, 0x9F2E9CC}, set(), "plain"),
    (0x9F5D40C, 88, {0x9F28B88, 0x9F2BCEC}, set(), "ref"),
    (0x9F00B14, 92, {0x9F465C0, 0x9F2BCEC}, {GLOBALS + 0x64}, "ref"),
    (0x9F60250, 108, {0x9F2FF90, 0x9F35D34}, set(), "ref"),
]
IDS = [0x1A38, 0x1932, 0x1517, 0x12FD, 0x1300]
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xF3000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 0x1F][(case // 3 + 3 * j) % 8] for j in range(8)]
            table = bytearray(rng.randbytes(0x1000))
            glob = bytearray(rng.randbytes(0x100))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x100))
            sync = bytearray(rng.randbytes(0x100))
            if kind == "ids":
                if rng.random() < 0.5:
                    state[4] = rng.choice(IDS)
                elif rng.random() < 0.5:
                    state[4] = rng.choice(IDS) ^ (1 << rng.randrange(0, 16))
            elif kind == "ref":
                state[4] = base + BLOCK + 2 * rng.randrange(0, 0x30)
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block)), (base + 0x110400, bytes(sync))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n == 0, "each callee runs at most once"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if off + T in ZERO_OR_RANDOM and oracle.rng.random() < 0.5:
                    out[2] = 0
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
