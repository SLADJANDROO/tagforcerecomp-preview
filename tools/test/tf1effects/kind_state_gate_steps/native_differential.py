"""Ten EU kind state gates against original instruction words.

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
    (0x9ED914C, 136, {0x9ED91D4, 0x9ED988C}, set(), "cardstate"),
    (0x9EE313C, 136, {0x9ED3010, 0x9ED3044}, {RECORDS + 0xC}, "opposing2"),
    (0x9EFB660, 140, {0x9F2A3FC, 0x9F2BCEC}, {GLOBALS + 0x60}, "announce"),
    (0x9EFBF30, 132, {0x9F4A7A0, 0x9F2E90C}, set(), "followup"),
    (0x9F64AE0, 64, {0x9F659B4, 0x9F675B0}, set(), "range"),
    (0x9EB42EC, 124, {0x9F62DD0, 0x9F62D88}, {GLOBALS + 0xC0, GLOBALS + 0xC4}, "postonce"),
    (0x9F40FB4, 136, {0x9F62D88, 0x9F62DD0}, {0x10D0C0, 0x10D0C2, 0x10D8D0, 0x10D8CC}, "event15"),
    (0x9F41CFC, 132, {0x9F62D88, 0x9F62DD0}, {0x10D0C2, 0x10D8D0, 0x10D8CC, 0x111C64, 0x111C68}, "event3d"),
    (0x9F41F88, 132, {0x9F62D88, 0x9F62DD0}, {0x10D0C0, 0x10D8D0, 0x10D0C2, 0x10D0C4, 0x10D0C6, 0x10D8CC}, "event3e"),
    (0x9EDC44C, 136, {0x9F4D2B8}, {RECORDS + 0x1C}, "flaglookup"),
]
ZERO_OR_RANDOM = {0x9ED3010, 0x9ED3044, 0x9F2A3FC, 0x9F4A7A0, 0x9F62DD0, 0x9F4D2B8}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, relocation_pairs={(root, 10): [26]} if kind == "postonce" else {}, cpu_model=UC_CPU_MIPS32_24KF)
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
            if kind == "cardstate":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                put2(block, at, rng.choice([0x1694, 0x1506, 0x1694, rng.getrandbits(16)]))
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | (rng.choice([5, 5, rng.getrandbits(6)]) << 6))
                block[at + 3] = (block[at + 3] & 0xCF) | ((1 if rng.random() < 0.6 else rng.getrandbits(2)) << 4)
            elif kind == "opposing2":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0xC, 0 if rng.random() < 0.5 else rng.getrandbits(32))
                ret_value[0x9ED3010] = rng.choice([0, 1, rng.getrandbits(32)])
                ret_value[0x9ED3044] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "announce":
                state[4] = refptr()
                put(glob, 0x60, rng.choice([0, 1, rng.getrandbits(32)]))
                ret_value[0x9F2A3FC] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "followup":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | (rng.choice([0x16, 0x16, 0x16, rng.getrandbits(6)]) << 6))
                ret_value[0x9F4A7A0] = rng.choice([0, 1, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])
            elif kind == "range":
                state[4] = rng.choice([0, 0x28, 0x29, 0x2A, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32)])
                ret_value[0x9F659B4] = rng.choice([0, 1, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32)])
            elif kind == "postonce":
                put(glob, 0xC0, rng.choice([0, 0, rng.getrandbits(32)]))
                put(glob, 0xC4, rng.choice([0, 1, rng.getrandbits(32)]))
                ret_value[0x9F62DD0] = rng.choice([0, 0, 1, rng.getrandbits(32)])
            elif kind in ("event15", "event3d", "event3e"):
                put2(table, 0x10C0, rng.choice([0, 0x8000, rng.getrandbits(16)]))
                put2(table, 0x10C2, rng.choice([0, rng.getrandbits(16)]))
                put(t2, 0xD0, rng.choice([0, 0, 1, 1, 2, rng.getrandbits(32)]))
                put(glob, 0x64, rng.getrandbits(32))
                ret_value[0x9F62DD0] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "flaglookup":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | ((0x23 if rng.random() < 0.3 else rng.getrandbits(6)) << 6))
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0x1C, rng.choice([0, 1, 2, 3, rng.getrandbits(32)]))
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
