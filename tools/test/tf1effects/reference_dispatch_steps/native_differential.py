"""Ten EU reference dispatchers against original instruction words.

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
    (0x9ED43C0, 100, {0x9F4D2B8, 0x9ED319C}, set(), "gate"),
    (0x9EEAA80, 100, {0x9F4D2B8, 0x9EE5ADC}, set(), "gate"),
    (0x9EFAE44, 100, {0x9F4DB54, 0x9EE5ADC}, {TABLE + 0xF88}, "specialcount"),
    (0x9ED8CD4, 104, {0x9ED3010, 0x9ED3044}, {GLOBALS + 0x6C}, "phase"),
    (0x9EDA9F0, 104, {0x9F465C0, 0x9EDA614}, set(), "effect"),
    (0x9EDB030, 104, {0x9F4DB54, 0x9E9D5DC}, {GLOBALS + 0x6C}, "ownerquery"),
    (0x9EE25B0, 104, {0x9F4DC3C, 0x9EB4918}, {0xFC2D0}, "list"),
    (0x9EDD390, 100, {0x9ED2FA4, 0x9F4F550}, set(), "paircount"),
    (0x9EFA76C, 100, {0x9F2E210, 0x9F2FEBC}, {TABLE + 0xF88}, "specialmode"),
    (0x9EFAA2C, 100, {0x9F2A7EC, 0x9E9964C}, set(), "queuehalf"),
]
ZERO_OR_RANDOM = {0x9F4D2B8, 0x9F4DB54, 0x9ED3010, 0x9ED3044, 0x9F465C0, 0x9E9D5DC, 0x9F4DC3C, 0x9F4F550}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFD000000 + root * 3 + case)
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
            state[4] = refptr()
            at = state[4] - base - BLOCK
            if kind == "gate":
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | ((0x23 if rng.random() < 0.5 else rng.getrandbits(6)) << 6))
            elif kind in ("specialcount", "specialmode"):
                put(table, 0xF88, rng.choice([0x7F, 0x80, 0x80, rng.getrandbits(32)]))
            elif kind == "phase" or kind == "ownerquery":
                put(glob, 0x6C, rng.choice([2, 2, 2, 0, 1, rng.getrandbits(32)]))
            elif kind == "effect":
                block[at + 2] = (block[at + 2] & 1) | (rng.choice([0, 1, 2, 4, 5, 6, 9, rng.getrandbits(5)]) << 1) | (rng.getrandbits(2) << 6)
            elif kind == "list":
                listed = rng.choice([0, 1, 5, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32)])
                ret_value[0x9F4DC3C] = listed
                ret_value[0x9EB4918] = (listed + rng.choice([-1, 0, 1, 2])) & 0xFFFFFFFF
            elif kind == "paircount":
                follow = rng.choice([0, 1, 5, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32)])
                ret_value[0x9ED2FA4] = follow
                ret_value[0x9F4F550] = rng.choice([0, (follow + rng.choice([-1, 0, 1])) & 0xFFFFFFFF, rng.getrandbits(32)])
            elif kind == "queuehalf":
                put2(block, at + 0xC, rng.choice([1, 2, 2, 1, 0, rng.getrandbits(16)]))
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
