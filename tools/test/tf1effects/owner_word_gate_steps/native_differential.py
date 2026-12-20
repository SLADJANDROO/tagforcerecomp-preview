"""Ten EU owner word gates against original instruction words.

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
    (0x9EDB38C, 124, {0x9F0FB94, 0x9F24428}, {RECORDS + 0x10}, "pair"),
    (0x9EDE970, 128, {0x9ED3110, 0x9ED3010}, {RECORDS + 0xC}, "ownerword"),
    (0x9EDD7C8, 132, {0x9F4D13C, 0x9F4C490}, {GLOBALS + 0x6C}, "rating"),
    (0x9EE0444, 132, {0x9ED30B8, 0x9EDBDFC}, {RECORDS + 0x10}, "forwardowner"),
    (0x9ED5A2C, 132, {0x9F4C704, 0x9ED2DCC}, set(), "state"),
    (0x9EDB408, 132, {0x9F67950, 0x9F4735C}, set(), "opposing"),
    (0x9E6CAD8, 112, {0x9F56DA8}, {RECORDS + 0x38}, "slottoggle"),
    (0x9F16E38, 124, {0x9F49E18}, {0x10AFAC}, "cardmatch"),
    (0x9EED280, 124, {0x9E9964C, 0x9E99478}, {TABLE + 0xF88}, "modepair"),
    (0x9EFB464, 132, {0x9E998C4, 0x9F35970}, {TABLE + 0xF88, GLOBALS + 0x11C}, "modecommand"),
]
ZERO_OR_RANDOM = {0x9F24428, 0x9ED3110, 0x9ED3010, 0x9F4D13C, 0x9F4C490, 0x9ED30B8, 0x9F4C704, 0x9ED2DCC, 0x9F67950}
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
            ret_value = {}
            if kind == "pair":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0x10, 0 if rng.random() < 0.5 else rng.getrandbits(32))
                ret_value[0x9F24428] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "ownerword":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0xC, 0 if rng.random() < 0.5 else rng.getrandbits(32))
                ret_value[0x9ED3110] = rng.choice([0, 1, rng.getrandbits(32)])
                ret_value[0x9ED3010] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "rating":
                state[4] = refptr()
                put(glob, 0x6C, rng.choice([0, 2, rng.getrandbits(32)]))
                ret_value[0x9F4D13C] = rng.choice([0, 1, 2, 3, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])
                ret_value[0x9F4C490] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "forwardowner":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0x10, 0 if rng.random() < 0.4 else rng.getrandbits(32))
                ret_value[0x9ED30B8] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "state":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | ((0x23 if rng.random() < 0.4 else rng.getrandbits(6)) << 6))
                ret_value[0x9F4C704] = rng.choice([0, 0, 1, rng.getrandbits(32)])
                ret_value[0x9ED2DCC] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "opposing":
                state[4] = refptr()
                state[5] = 0 if rng.random() < 0.15 else refptr()
                ret_value[0x9F67950] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "slottoggle":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[5] = rng.randrange(0, 10)
                put2(records, (state[4] & 1) * 0xFAC + 0x38 + state[5] * 20, 0 if rng.random() < 0.5 else rng.getrandbits(16))
            elif kind == "cardmatch":
                state[5] = rng.randrange(0, 16)
                entry = int.from_bytes(tbl[0xAC + state[5] * 4:0xB0 + state[5] * 4], "little")
                state[4] = rng.choice([0x1716, 0x1698, (entry >> 13) & 0x1FFF, rng.getrandbits(13), 0x1716, 0x1698])
            elif kind == "modepair":
                state[4] = refptr()
                put(table, 0xF88, rng.choice([0x7F, 0x80, rng.getrandbits(32)]))
            elif kind == "modecommand":
                state[4] = refptr()
                put(table, 0xF88, rng.choice([0x7F, 0x7F, 0x80, rng.getrandbits(32)]))
                put2(glob, 0x11C, rng.choice([6, 6, 0, rng.getrandbits(16)]))
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block)), (base + 0x10AF00, bytes(tbl))]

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
