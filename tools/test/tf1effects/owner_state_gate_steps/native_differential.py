"""Ten EU owner state gates against original instruction words.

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
ROOTS = [
    (0x9EDAE60, 144, {0x9F4DB54}, set(), "behind"),
    (0x9EDD264, 144, {0x9F4D2B8, 0x9EDD064}, {RECORDS + 0xC}, "wordcode"),
    (0x9EDD94C, 144, {0x9F465C0, 0x9ED30B8}, {RECORDS + 0x10}, "ratedword"),
    (0x9EF8840, 144, {0x9F2FF90, 0x9F35970}, set(), "marknotify"),
    (0x9F1F734, 144, {0x9F55818, 0x9F240B4}, {RECORDS}, "sendrated"),
    (0x9F35A18, 144, {0x9F679C8, 0x9F35580}, {RECORDS}, "masked"),
    (0x9E86AE0, 148, {0x9E9D5DC, 0x9F4DC3C}, {RECORDS, 0xFC188}, "ratingtwo"),
    (0x9ED45D8, 148, {0x9F4DB54, 0x9ED2F9C}, {TABLE + 0x5A0}, "turnowner"),
    (0x9F08C68, 148, {0x9F2BCEC}, {GLOBALS + 0x60}, "announce2"),
    (0x9F62320, 148, {0x9F62E50}, {0x10C080, 0x112284}, "copyblock"),
]
ZERO_OR_RANDOM = {0x9F4DB54, 0x9F4D2B8, 0x9EDD064, 0x9F465C0, 0x9ED30B8, 0x9F679C8, 0x9F35580, 0x9E9D5DC, 0x9ED2F9C}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFF000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 0x1F][(case // 3 + 3 * j) % 8] for j in range(8)]
            table = bytearray(rng.randbytes(0x1200))
            glob = bytearray(rng.randbytes(0x200))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x400))
            def put(buf, off, v):
                buf[off:off + 4] = (v & 0xFFFFFFFF).to_bytes(4, "little")
            def put2(buf, off, v):
                buf[off:off + 2] = (v & 0xFFFF).to_bytes(2, "little")
            def rd2(buf, off):
                return int.from_bytes(buf[off:off + 2], "little")
            def refptr():
                return base + BLOCK + 4 * rng.randrange(0, 0x30)
            def slotval(side, slot):
                at = side * 0xFAC + 0x30 + slot * 20
                return ((records[at + 1] >> 5) & 1) + 2 * ((rd2(records, at + 2) >> 6) & 0xFF)
            def signed(v):
                return v - (1 << 32) if v >= 1 << 31 else v
            tbl = bytearray(rng.randbytes(0x200))
            t2 = bytearray(rng.randbytes(0x200))
            ret_value = {}
            def setkind(at, k):
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | (k << 6))
            if kind == "behind":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([6, 6, 6, rng.getrandbits(6)]))
            elif kind == "wordcode":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0xC, 0 if rng.random() < 0.5 else rng.getrandbits(32))
            elif kind == "ratedword":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0x10, 0 if rng.random() < 0.4 else rng.getrandbits(32))
            elif kind == "marknotify":
                state[4] = refptr()
                state[5] = refptr()
                at = state[4] - base - BLOCK
                put2(block, at + 0xC, 0 if rng.random() < 0.4 else rng.getrandbits(16))
            elif kind == "sendrated":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[6] = rng.randrange(0, 12)
                ret_value[0x9F55818] = rng.choice([0, 5, 6, 7, 8, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32)])
            elif kind == "masked":
                state[5] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[6] = rng.randrange(0, 10)
            elif kind == "ratingtwo":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC, rng.choice([0, 0x7D0, 0x7D1, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)]))
                ret_value[0x9F4DC3C] = rng.choice([0, 1, 2, 3, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])
            elif kind == "turnowner":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([0x12, 0x12, 0x12, rng.getrandbits(6)]))
                put(block, at + 0x14, 0 if rng.random() < 0.3 else rng.getrandbits(32))
                put(table, 0x5A0, rng.choice([0, 1, block[at + 2] & 1, (block[at + 2] & 1) ^ 1, rng.getrandbits(32)]))
            elif kind == "announce2":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                put2(block, at + 0xC, rng.choice([1, 2, 2, 1, rng.getrandbits(16)]))
                put(glob, 0x60, rng.choice([0, 1, rng.getrandbits(32)]))
            elif kind == "copyblock":
                state[4] = rng.choice([0, 1, 2, 3, 4, 0xFFFFFFFF, rng.getrandbits(32)])
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block)), (base + 0x10AF00, bytes(tbl)), (base + 0x10D800, bytes(t2))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < 2, "each callee runs at most twice"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if off + T in ZERO_OR_RANDOM and oracle.rng.random() < 0.5:
                    out[2] = 0
                if off + T in ret_value:
                    out[2] = ret_value[off + T]
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
