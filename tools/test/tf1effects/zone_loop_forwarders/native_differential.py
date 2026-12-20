"""Ten EU duel routines that call another function for every player and zone, search the zone list, prune effect lists
or consume a pending record, against the original instruction words.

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
RECORDS, BLOCK = 0x10E4EC, 0x113000
ENTRIES = RECORDS + 0x276C
# A `lui` in a branch delay slot pairs with the use at the branch target, which can lie earlier in address order.
RELOCATION_PAIRS = {
    0x9F4475C: {(0x9F4475C - T, 27): [9]},
    0x9F447E4: {(0x9F447E4 - T, 28): [11]},
}
SPECIAL = 0x10C5A0
# (root, bytes, callees, relocated targets, kind)
ROOTS = [
    (0x9ED7A18, 120, {0x9F4E2C4}, set(), "two"),
    (0x9F2CE4C, 124, {0x9F2CDC4}, set(), "all"),
    (0x9F2D394, 124, {0x9F2CDC4}, set(), "monsters"),
    (0x9E6FA2C, 132, {0x9E6FA0C}, {0x10D8DC, 0x10D8E8}, "list"),
    (0x9E6FCB8, 164, {0x9E6FA0C}, {0x10D8DC, 0x10D8E8}, "listside"),
    (0x9F414CC, 132, {0x9F62D88}, {0x10D0C2, 0x10D0C4, 0x110444, 0x10D8CC}, "modebit"),
    (0x9F38E78, 136, {0x9F62D88}, {0x10D0C0, SPECIAL, 0x10C63C, 0x10D8CC}, "override"),
    (0x9F4475C, 136, {0x9F442E0}, {RECORDS}, "withcode"),
    (0x9F447E4, 144, {0x9F442E0}, {RECORDS}, "kindcode"),
    (0x9F52058, 140, {0x9F5153C}, set(), "count"),
]


def put(buf, off, v, n=4):
    buf[off:off + n] = (v & ((1 << (8 * n)) - 1)).to_bytes(n, "little")


def build_list(rng, recs, kinds, codes):
    n = rng.choice([0, 1, 1, 2, 3, 4, 5])
    if n == 0:
        return 0
    idx = sorted(rng.sample(range(1, 0x70), n))
    for k, i in enumerate(idx):
        at = 0x100 + ENTRIES - RECORDS + 8 * i
        put(recs, at, rng.choice(codes) if rng.random() < 0.7 else rng.getrandbits(16), 2)
        recs[at + 2] = (rng.getrandbits(4) << 4) | rng.choice(kinds)
        recs[at + 3] = rng.getrandbits(8)
        put(recs, at + 4, rng.getrandbits(16), 2)
        put(recs, at + 6, idx[k + 1] if k + 1 < n else 0, 2)
    return idx[0]


for root, size, callees, targets, kind in ROOTS:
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
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 8][(case // 3 + 3 * j) % 8] for j in range(8)]
            recs = bytearray(rng.randbytes(0x100)) + bytearray(rng.randbytes(0x3000))
            glob = bytearray(rng.randbytes(0x400))
            pend = bytearray(rng.randbytes(0x900))      # 0x10D000..
            spec = bytearray(rng.randbytes(0x200))      # 0x10C500..
            R = 0x100
            rate = rng.choice([0.0, 0.1, 0.5, 0.9, 1.0])
            if kind in ("list", "listside"):
                n = rng.choice([0, 1, 2, 5, rng.randrange(0, 10)])
                put(pend, 0x8E8 - 0, n)
                cards = []
                for i in range(n):
                    c = rng.getrandbits(16)
                    put(pend, 0x8EC + 4 * i, c, 2)
                    cards.append(c & 0x1FFF)
                want = rng.choice(cards) if cards and rng.random() < 0.7 else rng.getrandbits(13)
                if kind == "list":
                    state[4] = rng.choice([want, want, rng.getrandbits(32)])
                else:
                    state[4], state[5] = rng.choice([0, 1, 1, rng.getrandbits(32)]), rng.choice([want, want, rng.getrandbits(32)])
            elif kind == "modebit":
                put(pend, 0xC2, rng.choice([0, 1, 7, 31, 32, 33, rng.getrandbits(16)]), 2)
                put(pend, 0xC4, rng.choice([0, 0, 1, rng.getrandbits(16)]), 2)
            elif kind == "override":
                put(pend, 0xC0, rng.choice([0x8000, 0, rng.getrandbits(16)]), 2)
                for side in (0, 1):
                    put(spec, SPECIAL - 0x10C500 + 0xA8 + 20 * side, rng.choice([0, 1, rng.getrandbits(32)]))
            elif kind in ("withcode", "kindcode"):
                codes = [0x1111, 0x2222]
                state[4] = build_list(rng, recs, [0, 1, 2, 3, 4, 5, 6, 7, 0xF], codes)
                state[5] = rng.choice(codes + [rng.getrandbits(32)])
                if kind == "kindcode":
                    state[6] = rng.choice([0, 1, 2, 3, 5, 6, 7, rng.getrandbits(4), rng.getrandbits(32)])
                    state[7] = rng.choice([0, 1, rng.getrandbits(32)])
                else:
                    state[6] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "count":
                state[4] = rng.choice([0, 1, rng.getrandbits(32)])
            regions = [(SP - 128, rng.randbytes(160)), (base + 0x10C500, bytes(spec)), (base + 0x10D000, bytes(pend)),
                       (base + 0x111C00, bytes(glob)), (base + RECORDS - 0x100, bytes(recs))]

            def controlled(oracle, off, before, rate=rate):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < 30, "callee entered too often"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                out[2] = oracle.rng.getrandbits(32) if oracle.rng.random() < rate else 0
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
