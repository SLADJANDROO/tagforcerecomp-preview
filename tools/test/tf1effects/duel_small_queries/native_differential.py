"""Ten small EU duel helpers against original instruction words.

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
    (0x9F45460, 88, {0x9F4525C}, OV, "scan"),
    (0x9F454F8, 88, {0x9F4525C}, OV, "scan"),
    (0x9F46610, 104, {0x9F462C8}, OV, "scan"),
    (0x9F468F0, 92, {0x9F4631C}, {RECORDS + 0x3A}, "lookup"),
    (0x9F4694C, 92, {0x9F46378}, {RECORDS + 0x3A}, "lookup"),
    (0x9F4EFB8, 100, {0x9F4DF78}, {RECORDS}, "empty"),
    (0x9E6EE84, 64, {0x9E6EB94, 0x9E6EEC4}, set(), "chain"),
    (0x9F0C414, 76, {0x9F0C1F4}, {TABLE + 0xE6C}, "state"),
    (0x9EFED84, 128, {0x9EB28F0}, {RECORDS + 0x10, TABLE + 0x88}, "notify"),
    (0x9EEAF7C, 100, {0x9F2BCEC}, {GLOBALS + 0x60}, "mode"),
]
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xF2000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 0x1F][(case // 3 + 3 * j) % 8] for j in range(8)]
            table = bytearray(rng.randbytes(0x1000))
            glob = bytearray(rng.randbytes(0x100))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x100))
            ret_ptr = [0]
            if kind == "scan":
                pa, za = rng.getrandbits(1), rng.randrange(0, 11)
                table[0x5A0:0x5A4] = pa.to_bytes(4, "little")
                table[0x5BC:0x5C0] = za.to_bytes(4, "little")
                if rng.random() < 0.5:
                    state[4], state[5] = pa, za
                elif rng.random() < 0.5:
                    state[4] = pa
            elif kind == "lookup":
                state[4], state[5] = rng.getrandbits(1) | (rng.getrandbits(8) << 1 if rng.random() < 0.3 else 0), rng.randrange(0, 12)
                ret_ptr[0] = rng.choice([0, base + BLOCK + 2 * rng.randrange(0, 0x40)])
            elif kind == "empty":
                state[4], state[5] = rng.getrandbits(1), rng.randrange(0, 12)
                if rng.random() < 0.5:
                    at = (state[4] & 1) * 0xFAC + 0x30 + state[5] * 20
                    records[at:at + 2] = (int.from_bytes(records[at:at + 2], "little") & 0xE000).to_bytes(2, "little")
            elif kind == "state":
                ptr = base + BLOCK + rng.randrange(0, 0x80)
                table[0xE6C:0xE70] = ptr.to_bytes(4, "little")
                if rng.random() < 0.6:
                    lo = block[ptr - base - BLOCK + 2] & 1
                    hi = (block[ptr - base - BLOCK + 3] >> 6) & 1
                    state[4] = lo ^ hi
            elif kind == "notify":
                at = 2 * rng.randrange(0, 0x30)
                state[4] = base + BLOCK + at
                if rng.random() < 0.5:
                    table[0x88:0x90] = bytes(8)
                for side in (0, 1):
                    if rng.random() < 0.5:
                        records[side * 0xFAC + 0x10:side * 0xFAC + 0x14] = bytes(4)
            elif kind == "mode":
                at = 2 * rng.randrange(0, 0x30)
                state[4] = base + BLOCK + at
                glob[0x60:0x64] = rng.choice([0, 1, rng.getrandbits(32)]).to_bytes(4, "little")
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n == 0, "each callee runs at most once"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if kind == "lookup":
                    out[2] = ret_ptr[0]
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
