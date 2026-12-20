"""Ten EU slot card gates against original instruction words.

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
    (0x9F6258C, 88, {0x9F674A0, 0x9F624A0}, set(), "scaled"),
    (0x9ED46A4, 100, {0x9EB4C80}, set(), "rankowner"),
    (0x9EDB254, 100, {0x9EB4C80}, set(), "rankopponent"),
    (0x9ED7BB8, 116, {0x9F4D2B0}, set(), "tagged"),
    (0x9ED58BC, 120, {0x9F4EC5C}, set(), "queries"),
    (0x9F04858, 124, {0x9F4A7A0, 0x9F2F408}, {RECORDS}, "ninebit"),
    (0x9ED5498, 132, {0x9F44114}, {RECORDS + 0x14, 0x10F4AC}, "statequery"),
    (0x9F423F0, 156, {0x9F62D88}, {0x10D0C0, RECORDS + 0xC, 0x10D8D0, 0x10D8CC}, "cycle"),
    (0x9EDF05C, 172, {0x9F45A8C}, {TABLE + 0x5A4, TABLE + 0x5A8}, "pending"),
    (0x9EF05D8, 172, {0x9F2BCEC}, {GLOBALS + 0x60, GLOBALS + 0x6C}, "sendcode"),
]
ZERO_OR_RANDOM = {0x9EB4C80, 0x9F4D2B0, 0x9F4EC5C, 0x9F44114, 0x9F45A8C}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, literal_lui=None, relocation_pairs={(root, 16): [20]} if kind == "cycle" else None, cpu_model=UC_CPU_MIPS32_24KF)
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
            def slotid(side, slot, zero=0.3, special=None):
                at = (side & 1) * 0xFAC + 0x30 + slot * 20
                if rng.random() < zero:
                    put2(records, at, 0)
                elif special is not None and rng.random() < 0.4:
                    put2(records, at, special)
            t3 = bytearray(rng.randbytes(0x100))
            if kind == "scaled":
                state[4] = rng.getrandbits(32)
                k, j = rng.randrange(0, 0x20), rng.randrange(0, 0x20)
                put(block, 4 * (k + j), rng.choice([0, 1, 29, 30, 31, 60, 61, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(12)]))
                ret_value[0x9F674A0] = base + BLOCK + 4 * k
                ret_value[0x9F624A0] = j
            elif kind in ("rankowner", "rankopponent", "tagged", "queries", "statequery", "pending", "sendcode", "ninebit"):
                state[4] = refptr()
                at = state[4] - base - BLOCK
                if kind in ("tagged", "queries"):
                    setkind(at, rng.choice([0x23, 0x23, rng.getrandbits(6)]))
                if kind == "pending":
                    setkind(at, rng.choice([0x12, 0x13, rng.getrandbits(6)]))
                    state[5] = 0 if rng.random() < 0.4 else refptr()
                    if state[5]:
                        at2 = state[5] - base - BLOCK
                        put2(block, at2, rd2(block, at) if rng.random() < 0.3 else rng.getrandbits(16))
                    owner = block[at + 2] & 1
                    put(table, 0x5A4, rng.choice([owner, owner, rng.getrandbits(32)]))
                    put(table, 0x5A8, rng.choice([0, 0, rng.getrandbits(32)]))
                    block[at + 3] = (block[at + 3] & 0xCF) | ((0 if rng.random() < 0.5 else rng.getrandbits(2)) << 4)
                if kind == "sendcode":
                    put2(block, at, rng.choice([0x14FD, 0x137E, 0x14FD, 0x137E, rng.getrandbits(16)]))
                    put(glob, 0x60, rng.choice([block[at + 2] & 1, rng.getrandbits(1), rng.getrandbits(32)]))
                    put(glob, 0x6C, rng.choice([0, 1, rng.getrandbits(32)]))
                if kind == "statequery":
                    for pl in (0, 1):
                        put(records, pl * 0xFAC + 0x14, 0 if rng.random() < 0.4 else rng.getrandbits(32))
                    put(records, 0xFC0, 0 if rng.random() < 0.4 else rng.getrandbits(32))
            elif kind == "cycle":
                put2(table, 0x10C0, rng.getrandbits(16))
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0xC, rng.choice([0, 1, 2, 3, 7, rng.getrandbits(5), rng.getrandbits(32)]))
                put(t2, 0xD0, rng.choice([0, 1, 0x1F, 0x20, 0x21, 0x22, rng.getrandbits(6), rng.getrandbits(32)]))
                put(t2, 0xCC, rng.getrandbits(32))
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block)), (base + 0x10AF00, bytes(tbl)), (base + 0x10D800, bytes(t2)), (base + 0x110400, bytes(t3))]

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
