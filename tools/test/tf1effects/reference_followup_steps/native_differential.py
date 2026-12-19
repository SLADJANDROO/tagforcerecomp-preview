"""Ten small EU reference follow-up steps against original instruction words.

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
ZERO_OR_RANDOM = {0x9F465C0, 0x9F467F0, 0x9F43D74, 0x9F538AC}
ROOTS = [
    (0x9E7E88C, 68, {0x9F5A204}, {GLOBALS + 0x60}, "score"),
    (0x9E9D700, 76, {0x9F465C0, 0x9F467F0}, set(), "plain"),
    (0x9EDD31C, 116, {0x9F43D74, 0x9ED2FA4}, {RECORDS + 0x10}, "ref"),
    (0x9EE771C, 116, {0x9F54BF0, 0x9F2F408}, {RECORDS}, "ref"),
    (0x9EFF850, 124, {0x9F4A7A0, 0x9F2F408}, {RECORDS}, "ref"),
    (0x9F0BCDC, 84, {0x9F5A690, 0x9F4ADF4}, set(), "match"),
    (0x9F0913C, 92, {0x9EFF538, 0x9F2BCEC}, set(), "kind"),
    (0x9EBB02C, 96, {0x9EB9FC8, 0x9F538AC}, set(), "precheck"),
    (0x9EFDC88, 104, {0x9F2BCEC, 0x9EE6F48}, {TABLE + 0xF88}, "special"),
    (0x9F02A34, 108, {0x9F465C0, 0x9F35970}, set(), "ref"),
]
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xF4000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 0x1F][(case // 3 + 3 * j) % 8] for j in range(8)]
            table = bytearray(rng.randbytes(0x1000))
            glob = bytearray(rng.randbytes(0x100))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x100))
            ret_value = {}
            if kind == "ref":
                state[4] = base + BLOCK + 4 * rng.randrange(0, 0x10)
                if root + T == 0x9EDD31C and False:
                    pass
                for side in (0, 1):
                    if rng.random() < 0.3:
                        records[side * 0xFAC + 0x10:side * 0xFAC + 0x14] = bytes(4)
            elif kind == "score":
                turn = rng.getrandbits(1)
                glob[0x60:0x64] = turn.to_bytes(4, "little")
                if rng.random() < 0.5:
                    state[4] = turn
                elif rng.random() < 0.5:
                    state[4] = turn ^ 1
            elif kind == "match":
                state[4] = rng.choice([rng.getrandbits(32), rng.randrange(0, 0x30), 0xFFFFFFFF - rng.randrange(0, 4)])
                if rng.random() < 0.5:
                    ret_value[0x9F5A690] = (state[4] & 0xFFFF) | (rng.getrandbits(16) << 16)
            elif kind == "kind":
                state[4] = base + BLOCK + 2 * rng.randrange(0, 0x30)
                if rng.random() < 0.5:
                    at = state[4] - base - BLOCK + 2
                    hw = int.from_bytes(block[at:at + 2], "little")
                    block[at:at + 2] = ((hw & ~0xFC0) | (2 << 6)).to_bytes(2, "little")
            elif kind == "precheck":
                ret_value[0x9EB9FC8] = rng.choice([1, 0, 2, rng.getrandbits(32)])
            elif kind == "special":
                state[4] = base + BLOCK + 2 * rng.randrange(0, 0x30)
                if rng.random() < 0.5:
                    table[0xF88:0xF8C] = (0x80).to_bytes(4, "little")
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block))]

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
