"""Ten EU reference predicates and small steps against original instruction words.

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
    (0x9F137E4, 120, {0x9F0FB30}, set(), "mode"),
    (0x9EF8AB4, 124, {0x9F2A3FC}, {TABLE + 0xF88, TABLE + 0xF8C}, "countdown"),
    (0x9F4DBB4, 136, {0x9F4DB54}, {0x110444, TABLE + 0x5A0, TABLE + 0x5A4, TABLE + 0x664, TABLE + 0x678}, "overrides"),
    (0x9EC310C, 140, {0x9F537D8}, {RECORDS}, "slotfails"),
    (0x9EDDC40, 140, {0x9F67950}, {RECORDS}, "accepted"),
    (0x9EE1F20, 140, {0x9F44114}, {RECORDS + 0x14}, "kindfive"),
    (0x9E6D488, 144, {0x9F679C0}, set(), "listed"),
    (0x9EBD1C0, 144, {0x9F538AC}, {RECORDS + 0x38, RECORDS + 0x36}, "confirmed"),
    (0x9ED725C, 144, {0x9F4C490}, {RECORDS + 0x10, GLOBALS + 0x6C}, "side"),
    (0x9ED8F00, 144, {0x9ED2FA4}, {RECORDS + 0x10, RECORDS + 0xC}, "follow"),
]
ZERO_OR_RANDOM = {0x9F0FB30, 0x9F537D8, 0x9F67950, 0x9F44114, 0x9F679C0, 0x9F538AC, 0x9F4C490, 0x9F4DB54}
LISTED = [0x19BD, 0x152E, 0x1476, 0x13E8, 0x1370, 0x133D, 0x1286]
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xF7000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 0x1F][(case // 3 + 3 * j) % 8] for j in range(8)]
            table = bytearray(rng.randbytes(0x1200))
            glob = bytearray(rng.randbytes(0x200))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x400))
            ov = bytearray(rng.randbytes(0x100))
            ret_value = {}
            def put(buf, off, v):
                buf[off:off + 4] = (v & 0xFFFFFFFF).to_bytes(4, "little")
            def put2(buf, off, v):
                buf[off:off + 2] = (v & 0xFFFF).to_bytes(2, "little")
            if kind in ("mode", "countdown", "accepted", "kindfive", "side", "follow"):
                state[4] = base + BLOCK + 4 * rng.randrange(0, 0x30)
                at = state[4] - base - BLOCK
            if kind == "mode":
                if rng.random() < 0.5:
                    block[at + 3] = (block[at + 3] & 0xCF) | 0x10
                if rng.random() < 0.5:
                    hw = int.from_bytes(block[at + 2:at + 4], "little")
                    put2(block, at + 2, (hw & ~0xFC0) | (5 << 6))
                put2(block, at, rng.choice([0x1694, 0x1503, rng.getrandbits(16)]))
            elif kind == "countdown":
                put(table, 0xF88, rng.choice([0x7F, 0x80, 0x80, rng.getrandbits(32)]))
                put(table, 0xF8C, rng.choice([0, 1, 5, rng.getrandbits(32)]))
            elif kind == "overrides":
                put(ov, 0x44, rng.choice([0, 1, rng.getrandbits(32)]))
                state[4] = rng.getrandbits(1)
                for off in (0x5A0, 0x5A4):
                    put(table, off, state[4] if rng.random() < 0.6 else rng.getrandbits(1))
                for off in (0x664, 0x678):
                    if rng.random() < 0.4:
                        put2(table, off, rng.getrandbits(16) & 0xE000)
            elif kind == "slotfails":
                state[4] = base + BLOCK + 4 * rng.randrange(0, 0x30)
                state[5] = (block[state[4] - base - BLOCK + 2] & 1) if rng.random() < 0.6 else rng.getrandbits(1)
                state[6] = rng.randrange(-3, 9) & 0xFFFFFFFF
                for pl in (0, 1):
                    for s in range(-3, 9):
                        if rng.random() < 0.3:
                            at2 = pl * 0xFAC + 0x30 + s * 20
                            if at2 >= 0:
                                put2(records, at2, int.from_bytes(records[at2:at2 + 2], "little") & 0xE000)
            elif kind == "accepted":
                hw = int.from_bytes(block[at + 2:at + 4], "little")
                put2(block, at + 2, (hw & ~0xFC0) | ((0x16 if rng.random() < 0.7 else rng.getrandbits(6)) << 6))
                if rng.random() < 0.7:
                    block[at + 0x15] |= 0x40
                block[at + 0x16] = (block[at + 0x16] & 0x87) | ((0xE if rng.random() < 0.7 else rng.getrandbits(4)) << 3)
            elif kind == "kindfive":
                hw = int.from_bytes(block[at + 2:at + 4], "little")
                put2(block, at + 2, (hw & ~0xFC0) | ((5 if rng.random() < 0.6 else rng.getrandbits(6)) << 6))
                for pl in (0, 1):
                    if rng.random() < 0.4:
                        put(records, pl * 0xFAC + 0x14, 0)
            elif kind == "listed":
                state[4] = rng.choice(LISTED) if rng.random() < 0.5 else rng.choice([rng.getrandbits(32), rng.getrandbits(13)])
            elif kind == "confirmed":
                state[5] = rng.getrandbits(1) | (rng.getrandbits(8) << 1 if rng.random() < 0.3 else 0)
                state[6] = rng.randrange(-3, 9) & 0xFFFFFFFF
                for pl in (0, 1):
                    for s in range(0, 9):
                        for off in (0x36, 0x38):
                            if rng.random() < 0.4:
                                put2(records, pl * 0xFAC + off + s * 20, 0)
            elif kind == "side":
                for pl in (0, 1):
                    if rng.random() < 0.3:
                        put(records, pl * 0xFAC + 0x10, 0)
                if rng.random() < 0.4:
                    put(glob, 0x6C, 0)
            elif kind == "follow":
                for pl in (0, 1):
                    for off in (0x10, 0xC):
                        if rng.random() < 0.3:
                            put(records, pl * 0xFAC + off, 0)
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block)),
                       (base + 0x110400, bytes(ov))]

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
