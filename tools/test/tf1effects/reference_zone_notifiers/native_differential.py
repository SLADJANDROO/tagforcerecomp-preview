"""Ten EU duel routines built around a packed reference (seven per-zone notifying walks, a kind/value test, a table
search and a card-value dispatch), against the original instruction words.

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
# A `lui` in a branch delay slot pairs with the use at the branch target, which can lie earlier in address order.
RELOCATION_PAIRS = {0x9E7C7F0: {(0x9E7C7F0 - T, 21): [10]}}
M = 0x9EB4778
# (root, bytes, callees, relocated targets, kind, callee call limit)
ROOTS = [
    (0x9EEAAE4, 144, {M, 0x9F2CCE4}, set(), "ref", 30),
    (0x9EFE760, 144, {M, 0x9F2CCE4}, set(), "ref", 30),
    (0x9F0822C, 144, {M, 0x9F2CCE4}, set(), "ref", 30),
    (0x9EF8128, 148, {M, 0x9F2CCE4}, set(), "ref", 30),
    (0x9F617D8, 136, {M, 0x9F30A80}, set(), "ref", 30),
    (0x9F08BD0, 152, {M, 0x9F2E210}, {0x111C60}, "ref", 60),
    (0x9EFE94C, 152, {M, 0x9F30770}, {0x111C60}, "ref", 60),
    (0x9ED3044, 116, {0x9EC72B8, 0x9ED2DCC}, set(), "test", 30),
    (0x9E7C7F0, 120, {0x9E7C420, 0x9E881A4}, {0x10C384, 0xFE1C0}, "table", 300),
    (0x9EE8094, 120, {0x9F54D0C, 0x9F2A7EC}, set(), "value", 30),
]


for root, size, callees, targets, kind, limit in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, literal_lui=None,
                     relocation_pairs=RELOCATION_PAIRS.get(root + T), cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFF000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            recs = bytearray(rng.randbytes(0x100)) + bytearray(rng.randbytes(0x3000))
            glob = bytearray(rng.randbytes(0x400))
            spec = bytearray(rng.randbytes(0x200))      # 0x10C500..
            low = bytearray(rng.randbytes(0x100))       # 0x10C300..
            ref = RECORDS + 4 * rng.randrange(0, 0x200)
            roff = ref - (RECORDS - 0x100)
            state[4] = base + ref
            if rng.random() < 0.25:
                state[4:12] = [rng.getrandbits(32) for _ in range(8)]
                state[4] = base + ref
            if kind == "test":
                kindfield = rng.choice([0x23, 0x23, rng.getrandbits(6)])
                hw = int.from_bytes(recs[roff + 2:roff + 4], "little")
                hw = (hw & ~(0x3F << 6)) | (kindfield << 6)
                recs[roff + 2:roff + 4] = hw.to_bytes(2, "little")
            elif kind == "value":
                recs[roff:roff + 2] = rng.choice([0x19D0, 0x1744, 0x11D8, rng.getrandbits(16)]).to_bytes(2, "little")
            elif kind == "table":
                pass
            rate = rng.choice([0.0, 0.1, 0.5, 0.9, 1.0]) if kind != "table" else rng.choice([0.0, 0.0, 0.01, 0.5, 1.0])
            regions = [(SP - 128, rng.randbytes(160)), (base + 0x10C300, bytes(low)), (base + 0x10C500, bytes(spec)),
                       (base + 0x111C00, bytes(glob)), (base + RECORDS - 0x100, bytes(recs))]

            def controlled(oracle, off, before, rate=rate, limit=limit):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < limit, "callee entered too often"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                out[2] = oracle.rng.getrandbits(32) if oracle.rng.random() < rate else 0
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
