"""Ten EU slot check variants against original instruction words.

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
    (0x9EDB674, 168, {0x9F67950}, {RECORDS}, "markedcard"),
    (0x9EFFF34, 168, {0x9F2C388}, {RECORDS}, "notifybit"),
    (0x9EBB1A8, 172, {0x9F537D8}, {RECORDS, RECORDS + 0x38}, "slotgate"),
    (0x9EBEADC, 172, {0x9F537D8}, {RECORDS, RECORDS + 0x38}, "slotgate"),
    (0x9EC216C, 172, {0x9F538AC}, {RECORDS}, "slotgate"),
    (0x9EC3314, 172, {0x9F537D8}, {RECORDS, RECORDS + 0x36}, "slotgate"),
    (0x9EC4D84, 176, {0x9F4E708}, {RECORDS}, "slotgate"),
    (0x9ED67B8, 176, {0x9F5A244}, {RECORDS, RECORDS + 0x38}, "rating"),
    (0x9EC6A64, 180, {0x9F537D8}, {RECORDS}, "slotgate"),
    (0x9EF3048, 176, {0x9F358C0}, {RECORDS}, "notifyflag"),
]
LIT = {"notifyflag": {(0x9EF3048 - T, 35): 0x400}}
ZERO_OR_RANDOM = {0x9F537D8, 0x9F538AC, 0x9F4E708, 0x9F67950}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF, literal_lui=LIT.get(kind))
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFB000000 + root * 3 + case)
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
            if kind == "slotgate":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                state[5] = rng.choice([0, 1])
                state[6] = rng.randrange(-2, 9) & 0xFFFFFFFF
                sl = signed(state[6])
                if rng.random() < 0.5:
                    block[at + 2] = (block[at + 2] & 0xFE) | (state[5] ^ (0 if rng.random() < 0.5 else 1))
                sd = state[5] & 1
                if rng.random() < 0.3:
                    put2(records, sd * 0xFAC + 0x30 + sl * 20, rd2(records, 0) & 0xE000)
                for off in (0x36, 0x38):
                    if rng.random() < 0.45:
                        put2(records, sd * 0xFAC + off + sl * 20, 0)
                if rng.random() < 0.4:
                    nine = slotval(sd, sl)
                    h = rd2(block, at + 4)
                    put2(block, at + 4, (h & 0x803F) | (nine << 6))
            elif kind == "markedcard":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | ((0x16 if rng.random() < 0.7 else rng.getrandbits(6)) << 6))
                owner = block[at + 2] & 1
                flag = (owner ^ 1) if rng.random() < 0.7 else owner
                block[at + 0x15] = (block[at + 0x15] & 0xBD) | (flag << 1) | ((1 if rng.random() < 0.7 else 0) << 6)
                block[at + 0x16] = (block[at + 0x16] & 0x87) | ((0xE if rng.random() < 0.7 else rng.getrandbits(4)) << 3)
                put2(block, at + 0x14, rng.getrandbits(16) & (0x1FF if rng.random() < 0.7 else 0xFFFF))
            elif kind in ("notifybit", "notifyflag"):
                state[4] = refptr()
                at = state[4] - base - BLOCK
                sl = rng.randrange(0, 10)
                block[at + 2] = (block[at + 2] & 0xC1) | (sl << 1)
                block[at + 4] = (block[at + 4] & 0xFB) | (rng.getrandbits(1) << 2)
                if rng.random() < 0.7:
                    nine = slotval(block[at + 2] & 1, sl)
                    h = rd2(block, at + 4)
                    put2(block, at + 4, (h & 0x803F) | (nine << 6))
                    block[at + 4] = (block[at + 4] & 0xFB) | (rng.getrandbits(1) << 2)
            elif kind == "rating":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                owner = block[at + 2] & 1
                flag = (owner ^ 1) if rng.random() < 0.8 else owner
                sl = rng.randrange(0, 10)
                block[at + 0x15] = (block[at + 0x15] & 0xC1) | (flag << 1) | (sl << 2)
                if rng.random() < 0.3:
                    put2(records, flag * 0xFAC + 0x30 + sl * 20, rd2(records, 0) & 0xE000)
                if rng.random() < 0.6:
                    put2(records, flag * 0xFAC + 0x38 + sl * 20, 0)
                ret_value[0x9F5A244] = rng.choice([0, 0x7D0, 0x7D1, 0x7D2, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])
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
