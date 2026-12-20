"""Ten short EU duel routines that chain two or three native calls (first-success checks, guarded forwards, a pending
record flush and packed-reference helpers), against the original instruction words.

Arguments, tables and effect lists are random guest memory steered to both sides of every branch; native callees are
controlled doubles that clobber the caller-saved registers, compared (registers, HI/LO, memory) at every entry and at
exit. No original bytes are embedded here.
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
SP = 0x08810000
RECORDS = 0x10E4EC
# (root, bytes, callees, relocated targets, kind)
ROOTS = [
    (0x9EA7B3C, 88, {0x9F4C704, 0x9EA7A04}, set(), "args"),
    (0x9EA88A4, 88, {0x9F465C0, 0x9F28A68, 0x9F2BCEC}, set(), "args"),
    (0x9EB16D8, 92, {0x9EB14F4, 0x9F4B900}, {0x10C090, 0x111C78}, "mode"),
    (0x9EDE1D0, 96, {0x9F4D838, 0x9EDC1BC}, set(), "args"),
    (0x9F49C40, 96, {0x9F465C0, 0x9F4FAEC, 0x9F67A40}, set(), "args"),
    (0x9F3CDFC, 100, {0x9F450D8, 0x9F62D88}, {0x10D0C0, 0x10D0C2, 0x10D0C4, 0x10D0C6, 0x10D8CC}, "pending"),
    (0x9EEA380, 96, {0x9F0E974, 0x9F0E8AC, 0x9F2DCE4}, set(), "args"),
    (0x9EDF570, 100, {0x9ED30B8, 0x9ED3010, 0x9EDD064}, set(), "args"),
    (0x9EDB57C, 104, {0x9F54018, 0x9EC76B4, 0x9ED3110}, set(), "ref"),
    (0x9EE0520, 104, {0x9EC763C, 0x9ED2DF0, 0x9EE3264}, set(), "ref"),
]


for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, literal_lui=None,
                     relocation_pairs=None, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFF000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 8][(case // 3 + 3 * j) % 8] for j in range(8)]
            recs = bytearray(rng.randbytes(0x100)) + bytearray(rng.randbytes(0x3000))
            glob = bytearray(rng.randbytes(0x400))
            pend = bytearray(rng.randbytes(0x900))      # 0x10D000..
            low = bytearray(rng.randbytes(0x200))       # 0x10C000..
            if kind == "ref":
                state[4] = base + RECORDS + 4 * rng.randrange(0, 0x200)
            elif kind == "pending" and rng.random() < 0.5:
                pend[0xC0:0xC2] = rng.choice([0x8000, 0, 0x7FFF]).to_bytes(2, "little")
            rate = rng.choice([0.0, 0.1, 0.5, 0.9, 1.0])
            regions = [(SP - 128, rng.randbytes(160)), (base + 0x10C000, bytes(low)), (base + 0x10D000, bytes(pend)),
                       (base + 0x111C00, bytes(glob)), (base + RECORDS - 0x100, bytes(recs))]

            def controlled(oracle, off, before, rate=rate):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < 30, "callee entered too often"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if oracle.rng.random() < rate:
                    out[2] = oracle.rng.choice([oracle.rng.getrandbits(32), 0, 1, 2, 0xFFFFFFFF, 0x80000000])
                else:
                    out[2] = 0
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
