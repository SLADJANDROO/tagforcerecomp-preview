"""Ten EU reference forward gates against original instruction words.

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
    (0x9EDF944, 108, {0x9F4DB54, 0x9ED4084}, set(), "ownercount"),
    (0x9EED130, 108, {0x9F2A3FC, 0x9F299CC}, set(), "schedule"),
    (0x9F021D8, 108, {0x9F2BCEC, 0x9EE55C8}, {TABLE + 0xF88}, "specialforward"),
    (0x9F114E4, 108, {0x9F49CA0, 0x9ED5AB0}, set(), "slotpair"),
    (0x9F5C1EC, 108, {0x9EE38D8, 0x9E99478}, {TABLE + 0xF88}, "specialcountdown"),
    (0x9ED95D4, 112, {0x9ED30B8, 0x9F4A7A0}, set(), "indexfound"),
    (0x9EE2EA4, 112, {0x9F4DC3C, 0x9ED319C}, {0xFC320}, "listed"),
    (0x9F62E58, 64, {0x9F678C8, 0x9F675F0}, set(), "range"),
    (0x9F62E98, 64, {0x9F678C8, 0x9F67600}, set(), "range"),
    (0x9F0BC94, 72, {0x9F678F0, 0x9F67948}, set(), "selector"),
]
ZERO_OR_RANDOM = {0x9F4DB54, 0x9F2A3FC, 0x9F49CA0, 0x9EE38D8, 0x9ED30B8, 0x9F4DC3C}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF, literal_lui={(root, 2): 0xFFFE} if kind == "range" else None)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFE000000 + root * 3 + case)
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
            ret_value = {}
            if kind == "range":
                state[4] = rng.getrandbits(32)
                state[5] = rng.choice([0, 1, 0x1FFFF, 0x20000, 0xFFFE0000, 0xFFFFFFFF, 0x12345, rng.getrandbits(17), rng.getrandbits(32)])
            elif kind == "selector":
                state[4] = rng.choice([0, 5, 0x14, 0x15, 0x16, 0xFFFFFFFF, 0x80000000, rng.getrandbits(5)])
                ret_value[0x9F678F0] = state[4] if rng.random() < 0.5 else rng.getrandbits(5)
            elif kind in ("specialforward", "specialcountdown"):
                put(table, 0xF88, rng.choice([0x7F, 0x80, 0x80, rng.getrandbits(32)]))
                state[4] = refptr()
                state[5] = base + BLOCK + 2 * rng.randrange(0, 0x40)
            elif kind == "slotpair":
                state[6] = rng.choice([0, 3, 4, 5, 6, 0xFFFFFFFF, rng.getrandbits(32)])
            else:
                state[4] = refptr()
                at = state[4] - base - BLOCK
                if kind == "ownercount":
                    block[at + 0x16] = (block[at + 0x16] & 0xF3) | (rng.choice([0, 0, 0, 1, 2, 3]) << 2)
                    ret_value[0x9F4DB54] = rng.choice([0, 1, 2, 3, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])
                elif kind == "schedule":
                    block[at + 4] = (block[at + 4] & 0xFB) | (rng.getrandbits(1) << 2)
                elif kind == "indexfound":
                    hw = rd2(block, at + 2)
                    put2(block, at + 2, (hw & ~0xFC0) | ((2 if rng.random() < 0.7 else rng.getrandbits(6)) << 6))
                    ret_value[0x9F4A7A0] = rng.choice([0, 1, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32)])
                elif kind == "listed":
                    hw = rd2(block, at + 2)
                    put2(block, at + 2, (hw & ~0xFC0) | ((0x23 if rng.random() < 0.4 else rng.getrandbits(6)) << 6))
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n == 0, "each callee runs at most once"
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
