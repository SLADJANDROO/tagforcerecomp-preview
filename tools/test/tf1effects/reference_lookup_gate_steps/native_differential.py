"""Ten EU reference lookup gates against original instruction words.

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
    (0x9F090CC, 112, {0x9EE38D8, 0x9F2A7EC}, {TABLE + 0xF88}, "mode"),
    (0x9F11474, 112, {0x9F0E8AC, 0x9ED5AB0}, set(), "keylookup"),
    (0x9F4AB68, 112, {0x9F4ABF0, 0x9F67AE8}, {RECORDS + 0x3C}, "slotword"),
    (0x9ED7F2C, 116, {0x9F4F01C, 0x9F4A7A0}, set(), "modetwo"),
    (0x9EDB864, 116, {0x9EC763C, 0x9ED2DF0}, set(), "pairmatch"),
    (0x9F1DB00, 116, {0x9F67AF0, 0x9F240B4}, {RECORDS}, "send"),
    (0x9F20604, 116, {0x9F67950, 0x9F240B4}, {RECORDS}, "send"),
    (0x9E7E470, 116, {0x9F67900, 0x9F679D8}, {RECORDS}, "range"),
    (0x9ECF714, 116, {0x9F4A7A0, 0x9F2F8F4}, {RECORDS}, "zonecmd"),
    (0x9E9D080, 116, {0x9EB5640, 0x9F2CFDC}, set(), "packed"),
]
ZERO_OR_RANDOM = {0x9EE38D8, 0x9F67AE8, 0x9F67AF0, 0x9F67950, 0x9EB5640, 0x9F4F01C, 0x9EC763C, 0x9ED2DF0, 0x9F679D8, 0x9F4ABF0}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF, literal_lui={(root, 5): 0x8000, (root, 7): 0x464E} if kind == "packed" else None)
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
            if kind == "mode":
                put(table, 0xF88, rng.choice([0x7F, 0x80, 0x80, rng.getrandbits(32)]))
                state[4] = refptr()
            elif kind == "keylookup":
                state[6] = rng.choice([0, 3, 4, 5, 6, 0xFFFFFFFF, rng.getrandbits(32)])
                state[5] = rng.getrandbits(8) if rng.random() < 0.5 else rng.getrandbits(32)
                ret_value[0x9F0E8AC] = (state[5] & 0xFF) | (rng.getrandbits(24) << 8 if rng.random() < 0.5 else 0) if rng.random() < 0.6 else rng.getrandbits(32)
            elif kind == "slotword":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[5] = rng.randrange(0, 10)
            elif kind == "modetwo":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                block[at + 3] = (block[at + 3] & 0xCF) | ((2 if rng.random() < 0.7 else rng.getrandbits(2)) << 4)
                ret_value[0x9F4F01C] = rng.choice([0, 1, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])
                ret_value[0x9F4A7A0] = rng.choice([0, 1, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])
            elif kind == "pairmatch":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | ((0x23 if rng.random() < 0.4 else rng.getrandbits(6)) << 6))
            elif kind == "send":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[6] = rng.randrange(0, 12)
                put2(records, (state[4] & 1) * 0xFAC + 0x120 + state[6] * 4, rng.getrandbits(16))
            elif kind == "range":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[5] = rng.randrange(0, 10)
                ret_value[0x9F67900] = rng.choice([0, 4, 5, 6, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32)])
            elif kind == "zonecmd":
                state[4] = refptr()
                ret_value[0x9F4A7A0] = rng.choice([0, 1, 5, 0xFFFFFFFF, rng.getrandbits(8), rng.getrandbits(32)])
            elif kind == "packed":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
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
