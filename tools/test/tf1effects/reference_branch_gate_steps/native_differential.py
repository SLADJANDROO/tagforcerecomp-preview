"""Ten EU reference branch gates against original instruction words.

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
    (0x9EDA93C, 120, {0x9F4C704, 0x9EDA614}, {GLOBALS + 0x6C}, "phase"),
    (0x9EDB2B8, 120, {0x9ED3010, 0x9EB4918}, {GLOBALS + 0x60}, "modecode"),
    (0x9EE09B4, 120, {0x9EB4918, 0x9EB49C8}, {0x58C64}, "table"),
    (0x9EECF74, 120, {0x9F4EC5C, 0x9E9970C}, set(), "notify"),
    (0x9F1E52C, 120, {0x9F67948, 0x9F240B4}, {RECORDS}, "sendclass"),
    (0x9F61A5C, 120, {0x9EF32C0, 0x9F28B88}, {TABLE + 0xF88}, "result"),
    (0x9ED6DA0, 124, {0x9ED30B8, 0x9F4A7A0}, set(), "indirect"),
    (0x9F4AD84, 112, {0x9F469A8, 0x9F4FAEC}, set(), "resolve"),
    (0x9E72878, 128, {0x9E7DEB0, 0x9E6DF2C}, {RECORDS, 0x6FA0}, "keycheck"),
    (0x9EB31A4, 120, {0x9F5BC74, 0x9F38F00}, {GLOBALS + 0x68, GLOBALS + 0x64, TABLE + 0x84}, "postevent"),
]
ZERO_OR_RANDOM = {0x9F4C704, 0x9ED3010, 0x9EB4918, 0x9EB49C8, 0x9F4EC5C, 0x9F67948, 0x9EF32C0, 0x9ED30B8, 0x9F4FAEC, 0x9E6DF2C, 0x9F5BC74}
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
            ret_value = {}
            if kind == "phase":
                state[4] = refptr()
                put(glob, 0x6C, rng.choice([2, 2, 1, 3, rng.getrandbits(32)]))
                ret_value[0x9F4C704] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "modecode":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                put(glob, 0x60, (block[at + 2] & 1) if rng.random() < 0.6 else rng.choice([0, 1, rng.getrandbits(32)]))
                ret_value[0x9ED3010] = rng.choice([0, 1, rng.getrandbits(32)])
                ret_value[0x9EB4918] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "table":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | (rng.choice([7, 8, 9, 10, rng.getrandbits(6)]) << 6))
                ret_value[0x9EB4918] = rng.choice([0, 1, 1, 2, rng.getrandbits(32)])
                ret_value[0x9EB49C8] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "notify":
                state[4] = refptr()
                ret_value[0x9F4EC5C] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "sendclass":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[6] = rng.randrange(0, 12)
                put2(records, (state[4] & 1) * 0xFAC + 0x120 + state[6] * 4, rng.getrandbits(16))
            elif kind == "result":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                put(table, 0xF88, rng.choice([0x7E, 0x7E, rng.getrandbits(32)]))
                put2(block, at + 0xE, 0 if rng.random() < 0.5 else rng.getrandbits(16))
                ret_value[0x9EF32C0] = rng.choice([0, 0, 1, rng.getrandbits(32)])
            elif kind == "indirect":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | (rng.choice([0x16, 2, 2, 2, rng.getrandbits(6)]) << 6))
                ret_value[0x9ED30B8] = rng.choice([0, 1, rng.getrandbits(32)])
                ret_value[0x9F4A7A0] = rng.choice([0, 1, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])
            elif kind == "resolve":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                put2(block, at, (rng.getrandbits(3) << 13) | (0x1A74 if rng.random() < 0.6 else rng.getrandbits(13)))
                ret_value[0x9F469A8] = rng.choice([0xFFFFFFFF, 0, 5, rng.getrandbits(32)])
                ret_value[0x9F4FAEC] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "keycheck":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                ret_value[0x9E7DEB0] = rng.choice([0xFFFFFFFF, 0x80000000, rng.randrange(0, 12), rng.randrange(0, 12)])
                ret_value[0x9E6DF2C] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "postevent":
                put(glob, 0x68, 0xFFFF if rng.random() < 0.6 else rng.getrandbits(32))
                put(glob, 0x64, rng.getrandbits(32))
                put(table, 0x84, rng.choice([0, rng.getrandbits(32)]))
                ret_value[0x9F5BC74] = rng.choice([0, 0, 1, rng.getrandbits(32)])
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
