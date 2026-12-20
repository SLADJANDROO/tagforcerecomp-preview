"""Ten EU keyed state gates against original instruction words.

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
    (0x9EDD590, 152, {0x9F465C0, 0x9EDC98C}, {RECORDS + 0xC, TABLE + 0x5C4}, "ratedflag"),
    (0x9EB2B98, 156, {0x9F43470}, {0x10D8DC, 0x10D8E0, 0x10C084}, "slotcard"),
    (0x9EE1AA4, 156, {0x9ED6480}, set(), "kindfields"),
    (0x9ECB204, 156, {0x9F2C388, 0x9F30664}, {RECORDS + 0x3C}, "slotword"),
    (0x9EDBAB0, 156, {0x9ED30B8, 0x9F4D2B0}, set(), "keyedflag"),
    (0x9EDD140, 156, {0x9F4D2B0, 0x9F465C0}, set(), "keyedrating"),
    (0x9EDA360, 160, {0x9F4D2B0, 0x9F55BBC}, {RECORDS + 0xC}, "opposing3"),
    (0x9EDDCCC, 160, {0x9F44114}, set(), "counted"),
    (0x9F0A9CC, 160, {0x9E998D4, 0x9F28B88}, {TABLE + 0xF88, 0x111D1C, 0x111D1E, 0x111D20}, "modeschedule"),
    (0x9F153C8, 160, {0x9E99824, 0x9F0E80C}, {TABLE + 0xF98, 0x111D1E}, "countergate"),
]
ZERO_OR_RANDOM = {0x9F465C0, 0x9F4D2B0, 0x9ED30B8, 0x9F55BBC, 0x9F44114, 0x9F43470}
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
            if kind == "ratedflag":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0xC, 0 if rng.random() < 0.4 else rng.getrandbits(32))
                put(table, 0x5C4, rng.choice([0, rng.getrandbits(32)]))
                ret_value[0x9F465C0] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "slotcard":
                state[4] = rng.randrange(0, 16)
                put(t2, 0xE0, rng.choice([4, 4, 4, 0x4A, rng.getrandbits(32)]))
                put(table, 0x84, rng.choice([0, 1, rng.getrandbits(32)]))
            elif kind == "kindfields":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([0x16, 0x16, 0x16, rng.getrandbits(6)]))
                owner = block[at + 2] & 1
                b15 = (rng.getrandbits(8) & ~0x86) | ((owner if rng.random() < 0.7 else owner ^ 1) << 1) | (0x80 if rng.random() < 0.8 else 0)
                if rng.random() < 0.7:
                    b15 = (b15 & ~0x3C) | (rng.randrange(0, 5) << 2)
                block[at + 0x15] = b15
                block[at + 0x16] = (block[at + 0x16] & ~0x78) | ((0xE if rng.random() < 0.6 else rng.getrandbits(4)) << 3)
            elif kind == "slotword":
                state[4] = refptr()
            elif kind == "keyedflag":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([0x23, rng.getrandbits(6), rng.getrandbits(6)]))
                put2(block, at, rng.choice([0x169E, 0x167E, 0x15B6, rng.getrandbits(16)]))
                ret_value[0x9ED30B8] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "keyedrating":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([0x23, rng.getrandbits(6), rng.getrandbits(6)]))
                put2(block, at, rng.choice([0x17F6, 0x175B, rng.getrandbits(16)]))
            elif kind == "opposing3":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([0x23, rng.getrandbits(6), rng.getrandbits(6)]))
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0xC, 0 if rng.random() < 0.5 else rng.getrandbits(32))
            elif kind == "counted":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([0xF, 0xF, 0xF, rng.getrandbits(6)]))
                owner = block[at + 2] & 1
                block[at + 0x16] = (block[at + 0x16] & ~0x20) | ((owner if rng.random() < 0.7 else owner ^ 1) << 5)
                put2(block, at + 0x14, rng.choice([0, 0xBB7, 0xBB8, 0xBB9, 0xFFFF, rng.getrandbits(16)]))
            elif kind == "modeschedule":
                state[4] = refptr()
                put(table, 0xF88, rng.choice([0x7F, 0x7F, 0x80, 0x80, rng.getrandbits(32)]))
                for off in (0x11C, 0x11E, 0x120):
                    put2(glob, off, rng.getrandbits(16))
            elif kind == "countergate":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([5, 5, 5, rng.getrandbits(6)]))
                put(table, 0xF98, rng.choice([0, 1, 1, 0, 2, rng.getrandbits(32)]))
                put2(glob, 0x11E, rng.getrandbits(16))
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
