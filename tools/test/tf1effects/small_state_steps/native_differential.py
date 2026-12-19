"""Ten small EU state-word and record helpers against original instruction words.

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
    (0x9E91FA0, 72, {0x9E91D28}, {0x111CDC, 0x111CBC, 0x111CC8}, "run"),
    (0x9ED2FA4, 108, {0x9F4A888}, {RECORDS + 0xC}, "ownerword"),
    (0x9F03C14, 108, {0x9EB4778}, {TABLE + 0xE6C}, "pair"),
    (0x9E9964C, 120, {0x9E99404}, {0x111CFC, 0x111D00, 0x111D04, 0x111D0E}, "count"),
    (0x9F12744, 120, {0x9EB471C}, set(), "side"),
    (0x9F0BD30, 96, {0x9F0BC54}, set(), "class"),
    (0x9F39070, 84, {0x9F62C68}, {0x10C9D0, 0x10C9D4, 0x10C9D6, 0x10C9D8, 0x10C9DA, 0x10C9DC}, "stage"),
    (0x9F62C68, 108, set(), {0x112804, 0x112808, 0x11280C}, "append"),
    (0x9E8CDB8, 100, set(), {0x10D0BA, 0x10D0BC, 0x10D0BD, 0x10D0BE, 0x10D0BF}, "block"),
    (0x9F437D0, 116, set(), {RECORDS + 0x11C}, "flag"),
]
ZERO_OR_RANDOM = {0x9EB4778, 0x9EB471C}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xF6000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 0x1F][(case // 3 + 3 * j) % 8] for j in range(8)]
            table = bytearray(rng.randbytes(0x1200))
            glob = bytearray(rng.randbytes(0x200))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x400))
            q = bytearray(rng.randbytes(0x100))
            ret_value = {}
            def put(buf, off, v):
                buf[off:off + 4] = (v & 0xFFFFFFFF).to_bytes(4, "little")
            if kind == "ownerword":
                state[4] = base + BLOCK + 2 * rng.randrange(0, 0x30)
                ret_value[0x9F4A888] = rng.choice([rng.getrandbits(32), rng.randrange(0, 5), 0xFFFFFFFF])
            elif kind == "pair":
                ptr = base + BLOCK + rng.randrange(0, 0x80)
                put(table, 0xE6C, ptr)
                if rng.random() < 0.5:
                    state[4] = block[ptr - base - BLOCK + 2] & 1
                state[5] = rng.choice([0xB, rng.randrange(0, 0xB), rng.randrange(0xC, 0x30), 0xFFFFFFFF, rng.getrandbits(32)])
            elif kind == "count":
                put(glob, 0xFC, rng.choice([0, 1, rng.getrandbits(32)]))
                if rng.random() < 0.6:
                    put(glob, 0x100, state[4])
                put(glob, 0x104, rng.choice([3, 3, rng.getrandbits(32)]))
            elif kind == "side":
                state[4] = base + BLOCK + rng.randrange(0, 0x40)
                at = state[4] - base - BLOCK
                block[at + 7] = rng.choice([0, 1, 2, rng.getrandbits(8)])
                state[5] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "class":
                state[4] = rng.choice([0x19EF, 0x157E, rng.getrandbits(32), rng.getrandbits(13)])
                ret_value[0x9F0BC54] = rng.choice([0, base + BLOCK + 2 * rng.randrange(0, 0x40)])
                if ret_value[0x9F0BC54] and rng.random() < 0.4:
                    at = ret_value[0x9F0BC54] - base - BLOCK
                    block[at + 6:at + 8] = bytes(2)
            elif kind == "append":
                put(q, 0x04, rng.choice([1, 1, 1, 0, 2]))
                put(q, 0x08, rng.choice([rng.randrange(0, 0x30), (0xFFFFFFFF - rng.randrange(0, 3)), 0x7FE, 0x7FF, 0x80000000, 0x7FFFFFFF]))
                put(q, 0x0C, base + BLOCK + 0x80)
                state[4] = base + BLOCK + 0x20 + 2 * rng.randrange(0, 8)
            elif kind == "flag":
                state[4] = rng.choice([0, 1, rng.getrandbits(32)])
                state[6] = rng.choice([0, 1, rng.getrandbits(32)])
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block)), (base + 0x112800, bytes(q))]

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
