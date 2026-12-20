"""Ten EU duel routines that guard a packed reference through two or three native tests, against the original instruction words.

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
RELOCATION_PAIRS = {0x9E94098: {(0x9E94098 - T, 7): [10]}}
ROOTS = [
    (0x9ED7114, 120, {0x9ED2F9C, 0x9F43D74, 0x9ED30B8}, set(), "ref"),
    (0x9EDA868, 120, {0x9F44114, 0x9F24428, 0x9ED30B8}, set(), "ref"),
    (0x9EDB8D8, 128, {0x9F4A214}, set(), "ref"),
    (0x9EDBE60, 132, {0x9F4670C, 0x9F44114, 0x9F24428}, set(), "ref"),
    (0x9EDCA00, 132, {0x9ED2F9C, 0x9F43D74, 0x9F24428}, set(), "ref"),
    (0x9EDD50C, 132, {0x9ED5870, 0x9F52058, 0x9F52524}, {0x10C5A0, 0x10C5BC}, "args"),
    (0x9EE0CB4, 132, {0x9ED2DCC, 0x9ED3010, 0x9ED3110}, set(), "ref"),
    (0x9ED6AC0, 132, {0x9F469D0, 0x9ED30B8, 0x9F4A7A0}, set(), "ref"),
    (0x9F63638, 120, {0x9F67278, 0x9F674A0, 0x9F67188}, set(), "base"),
    (0x9EDBF88, 128, {0x9F24428}, {0x10E4EC}, "scan"),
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
            low = bytearray(rng.randbytes(0x200))       # 0x10CE00..
            if kind == "scan":
                for k in (0, 1):
                    cw = 0x100 + k * 0xFAC + 0xC
                    recs[cw:cw + 4] = rng.choice([0, 1, 2, 3, 5]).to_bytes(4, "little")
            if kind in ("ref", "scan", "base"):
                state[4] = base + RECORDS + 4 * rng.randrange(0, 0x200)
                roff = state[4] - base - (RECORDS - 0x100)
                if rng.random() < 0.5:
                    hw = int.from_bytes(recs[roff + 2:roff + 4], "little")
                    hw = (hw & ~(0x3F << 6)) | (0x23 << 6)
                    recs[roff + 2:roff + 4] = hw.to_bytes(2, "little")
                if rng.random() < 0.5:
                    recs[roff + 3] = (recs[roff + 3] & ~0x30) | 0x20
            if kind == "base" and rng.random() < 0.6:
                for z in range(0x100, 0x800):
                    if rng.random() < 0.7:
                        recs[z] = 0
            rate = rng.choice([0.0, 0.1, 0.5, 0.9, 1.0])
            regions = [(SP - 128, rng.randbytes(160)), (base + 0x10CE00, bytes(low)), (base + 0x10D000, bytes(pend)),
                       (base + 0x111C00, bytes(glob)), (base + RECORDS - 0x100, bytes(recs))]

            def controlled(oracle, off, before, rate=rate):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < 30, "callee entered too often"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if off in (0x9F67278 - T, 0x9F674A0 - T):
                    out[2] = oracle.rng.randrange(0, 0x40)
                elif off == 0x9F52058 - T:
                    out[2] = oracle.rng.choice([0, 1, 1, 2, 3, 0xFFFFFFFF])
                elif off == 0x9F52524 - T:
                    out[2] = oracle.rng.choice([0, 1, 1, 2])
                elif off == 0x9F4A214 - T:
                    out[2] = oracle.rng.choice([0xF00, 0x0F00, oracle.rng.getrandbits(32), 0])
                elif oracle.rng.random() < rate:
                    out[2] = oracle.rng.choice([oracle.rng.getrandbits(32), 0, 1, 2, 9, 0xFFFFFFFF, 0x80000000])
                else:
                    out[2] = 0
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
