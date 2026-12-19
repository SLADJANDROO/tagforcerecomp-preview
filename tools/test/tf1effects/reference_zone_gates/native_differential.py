"""Ten EU reference/zone gates against original instruction words.

Player records, request words, a pointer global and a reference block are random
guest memory steered to both sides of each comparison; native callees are
controlled doubles entered at most once, compared (registers, HI/LO, memory) at
the boundary and at exit. No original bytes are embedded here.
"""

import argparse, random, struct, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "common"))
from mips_caller import CallerOracle, STOP
from unicorn.mips_const import UC_CPU_MIPS32_24KF

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--prx", required=True)
p.add_argument("--library", required=True)
p.add_argument("--cases", type=int, default=2048)
p.add_argument("--only", type=lambda v: int(v, 0))
a = p.parse_args()
T = 0x9E6B800
TABLE, GLOBALS, RECORDS, BLOCK = 0x10C000, 0x111C00, 0x10E4EC, 0x113000
W_DA4, W_DA8, W_DC0, W_PTR, W_TAB = TABLE + 0x5A4, TABLE + 0x5A8, TABLE + 0x5C0, TABLE + 0xE6C, TABLE + 0x88
M = 0xFFFFFFFF
IDS = [6538, 6536, 5989, 5984, 6206, 100, 0]
# (root, bytes, callee, relocated lui targets)
ROOTS = [
    (0x9EDC4D4, 108, 0x9ED3110, {RECORDS + 0x14}, "ref"),
    (0x9EDD1DC, 136, 0x9F4EC5C, {RECORDS + 0x10}, "ref"),
    (0x9EDFEB0, 100, 0x9EDD064, {GLOBALS + 0x6C}, "ref"),
    (0x9EE00E4, 116, 0x9F44078, {RECORDS + 0x10}, "ref"),
    (0x9EE094C, 104, 0x9F4F4BC, {RECORDS + 0xC}, "ref"),
    (0x9EE143C, 132, 0x9F5A284, {W_DA8, W_DC0, W_DA4, RECORDS + 0x38}, "slot"),
    (0x9EE1700, 128, 0x9F4D2B0, set(), "ref"),
    (0x9EE1780, 120, 0x9F4ADF4, {W_DA8, W_DA4, W_DC0}, "ref"),
    (0x9EE5A64, 120, 0x9F24428, {W_PTR}, "ptr"),
    (0x9EEC3AC, 128, 0x9EB28F0, {RECORDS + 0x10, W_TAB}, "ref"),
]
SP = 0x08810000
EDGE = [0, 1, 2, 4, 5, 11, 18, 35, 0xFFFF, 0x80000000, M]
for root, size, callee, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {callee - T}, targets, native={},
                     cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xAB000000 + root * 7 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:9] = [EDGE[(case // 3 + 3 * j) % len(EDGE)] for j in range(5)]
            table = bytearray(rng.randbytes(0x1000))
            glob = bytearray(rng.randbytes(0x400))
            records = bytearray(rng.randbytes(0x2400))
            block = bytearray(rng.randbytes(0x400))
            refaddr = base + BLOCK + 0x40 + 4 * rng.randrange(8)
            at = refaddr - base - BLOCK
            header = rng.getrandbits(16)
            header = (header & ~0xFC0) | (rng.choice([18, 35, 35, 5, rng.getrandbits(6)]) << 6)
            block[at:at + 2] = struct.pack("<H", rng.choice(IDS) if rng.random() < 0.7 else rng.getrandbits(16))
            block[at + 2:at + 4] = struct.pack("<H", header)
            block[at - 24:at - 22] = struct.pack("<H", rng.getrandbits(16))
            if kind in ("ref",):
                state[4] = refaddr
                for player in (0, 1):
                    for off in (0xC, 0x10, 0x14):
                        records[player * 0xFAC + off:player * 0xFAC + off + 4] = rng.choice([0, 0, 1, 7]).to_bytes(4, "little")
                glob[0x6C:0x70] = rng.choice([2, 2, 1, 5]).to_bytes(4, "little")
                table[0x5A8 - 0:0x5A8 + 4] = rng.choice([0, 0, 3]).to_bytes(4, "little")
                table[0x5A4:0x5A8] = (header & 1 if rng.random() < 0.6 else rng.getrandbits(32)).to_bytes(4, "little")
                for i in range(2):
                    table[0x88 + 4 * i:0x8C + 4 * i] = rng.choice([0, 0, 1]).to_bytes(4, "little")
            if kind == "slot":
                table[0x5A8:0x5AC] = rng.choice([0, 0, 1]).to_bytes(4, "little")
                table[0x5A4:0x5A8] = rng.choice([0, 1, 2]).to_bytes(4, "little")
                table[0x5C0:0x5C4] = rng.randrange(-2, 8).to_bytes(4, "little", signed=True)
                for player in (0, 1):
                    for slot in range(-2, 8):
                        pos = player * 0xFAC + 0x38 + slot * 20
                        if 0 <= pos < len(records) - 4 and rng.random() < 0.4:
                            records[pos:pos + 2] = bytes(2)
            if kind == "ptr":
                table[0xE6C:0xE70] = refaddr.to_bytes(4, "little")
                bit = (header & 1) ^ ((header >> 14) & 1)
                state[4] = rng.choice([bit, bit, bit, rng.getrandbits(32)])
                state[5] = rng.choice([11, 11, rng.getrandbits(32)])
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)),
                       (base + GLOBALS, bytes(glob)), (base + RECORDS, bytes(records)),
                       (base + BLOCK, bytes(block))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n == 0, "each callee runs at most once"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if oracle.rng.random() < 0.5:
                    out[2] = 0
                if kind == "slot":
                    out[2] = oracle.rng.choice([0, 1, 3, 4, 5, M, 0x80000000])
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root), a.cases * 2, "reference-zone comparisons PASS", flush=True)
    o.require_coverage()
