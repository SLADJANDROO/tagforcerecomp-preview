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
    (0x9ED8C20, 180, {0x9EDD064}, {GLOBALS + 0x60, TABLE + 0x5A0, TABLE + 0x5BC, TABLE + 0x5A4, TABLE + 0x5C0}, "overridepair"),
    (0x9EBBD6C, 180, {0x9F53A90, 0x9F538AC}, {RECORDS}, "slotrating"),
    (0x9EBED20, 180, {0x9F45878, 0x9F53E44}, {RECORDS}, "slotkey"),
    (0x9EBF90C, 176, {0x9F538AC, 0x9F5153C}, {TABLE + 0x5A0, TABLE + 0x5BC, TABLE + 0x5A4, TABLE + 0x5C0}, "overridecmd"),
    (0x9EBFAC4, 180, {0x9F538AC, 0x9F679C8}, {RECORDS, RECORDS + 0x38}, "classpending"),
    (0x9EBBBE8, 184, {0x9F537D8, 0x9F53A90}, {RECORDS}, "pairrating"),
    (0x9EFC2AC, 180, {0x9F2BDF8}, {RECORDS + 0x10}, "notifyword"),
    (0x9ED84E8, 176, {0x9F537D8}, {GLOBALS + 0x60, TABLE + 0x5A0, TABLE + 0x5BC}, "blockallows"),
    (0x9EECDC4, 176, {0x9F35D34}, {GLOBALS + 0x60, TABLE + 0x5A0, RECORDS}, "keymatches"),
    (0x9F3A67C, 180, {0x9F52C00, 0x9F62D88}, {0x10D0C0, 0x10D0C2, GLOBALS + 0x7C, TABLE + 0x88, GLOBALS + 0x9C, GLOBALS + 0xA0, 0x110444, 0x10D8CC, GLOBALS + 0x60}, "reset"),
]
ZERO_OR_RANDOM = {0x9F538AC, 0x9F537D8, 0x9F53A90, 0x9F45878, 0x9F53E44, 0x9F679C8}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, literal_lui=None, cpu_model=UC_CPU_MIPS32_24KF)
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
            put(glob, 0x60, rng.choice([0, 1]) if kind in ("blockallows", "keymatches", "reset") else rng.choice([0, 1, 1, rng.getrandbits(32)]))
            t3 = bytearray(rng.randbytes(0x100))
            if kind == "overridepair":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([0x12, 0x13, 0x12, 0x13, rng.getrandbits(6)]))
                owner = block[at + 2] & 1
                kb = (block[at + 2] >> 1) & 0x1F
                if rng.random() < 0.7:
                    put(glob, 0x60, owner)
                for off, ov, kv in ((0x5A0, 0x5BC, 0), (0x5A4, 0x5C0, 0)):
                    put(table, off, rng.choice([owner, owner, owner ^ 1, rng.getrandbits(32)]))
                    put(table, ov, rng.choice([kb, kb, rng.getrandbits(32)]))
            elif kind in ("slotrating", "slotkey", "classpending", "pairrating"):
                state[4] = rng.getrandbits(32)
                state[5] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[6] = rng.randrange(0, 10)
                slotid(state[5], state[6], 0.3)
                if kind == "slotkey":
                    state[4] = refptr()
                if kind == "classpending":
                    state[5] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                    put2(records, (state[5] & 1) * 0xFAC + 0x38 + state[6] * 20, 0 if rng.random() < 0.3 else rng.getrandbits(16))
            elif kind == "overridecmd":
                state[4] = refptr()
                state[5] = rng.choice([0, 1, 2, rng.getrandbits(32)])
                state[6] = rng.randrange(0, 10)
                at = state[4] - base - BLOCK
                if rng.random() < 0.7:
                    block[at + 2] = (block[at + 2] & 0xFE) | (state[5] & 1)
                put(table, 0x5A4, rng.choice([state[5], rng.getrandbits(32)]))
                put(table, 0x5C0, rng.choice([state[6], rng.getrandbits(32)]))
            elif kind == "notifyword":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                put2(block, at + 0xC, rng.choice([0, 1, 2, 2, 1, rng.getrandbits(16)]))
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0x10, 0 if rng.random() < 0.4 else rng.getrandbits(32))
            elif kind == "blockallows":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([0xD, 0xD, 0xD, rng.getrandbits(6)]))
                turn = int.from_bytes(glob[0x60:0x64], "little")
                if rng.random() < 0.7:
                    block[at + 2] = (block[at + 2] & 0xFE) | (turn ^ 1)
                lo = rng.getrandbits(16)
                put2(block, at + 0x14, lo)
                put2(block, at + 0x16, rng.choice([lo, (lo + 1) & 0xFFFF, rng.getrandbits(16)]))
                for pl in (0, 1):
                    put(table, 0x5A0 + 56 * pl + 0x2C + 8, 0 if rng.random() < 0.3 else rng.getrandbits(32))
            elif kind == "keymatches":
                turn = int.from_bytes(glob[0x60:0x64], "little")
                ent = 0x5A0 + 56 * turn + 0x2C
                put(table, 0x5A0 + 56 * turn + 0x58, 0 if rng.random() < 0.7 else rng.getrandbits(32))
                side, slot = rng.choice([0, 1, 2, rng.getrandbits(32)]), rng.randrange(0, 12)
                put(table, ent, side)
                put(table, ent + 4, slot)
                at = (side & 1) * 0xFAC + 0x30 + slot * 20
                put(table, ent + 0xC, rng.choice([slotval(side & 1, slot), rng.getrandbits(32)]))
            elif kind == "reset":
                put(table, 0x88, rng.choice([2, rng.getrandbits(32)]))
                put(table, 0x8C, rng.choice([2, rng.getrandbits(32)]))
                put(glob, 0x7C, rng.choice([0, 1, rng.getrandbits(32)]))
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
