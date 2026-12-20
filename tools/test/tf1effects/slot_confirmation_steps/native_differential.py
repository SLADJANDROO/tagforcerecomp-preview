"""Ten EU slot confirmation gates against original instruction words.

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
    (0x9EC1BC8, 160, {0x9F537D8}, {RECORDS}, "unlesscheck"),
    (0x9EC5554, 160, {0x9F537D8}, {RECORDS}, "differentvalue"),
    (0x9EBEC7C, 164, {0x9F538AC}, {RECORDS, RECORDS + 0x38}, "withhalfword"),
    (0x9ED86DC, 164, {0x9F45B50}, {RECORDS}, "valuequery"),
    (0x9EDCE80, 164, {0x9F4E708}, {GLOBALS + 0x6C, RECORDS}, "wordbelow"),
    (0x9F12A74, 164, {0x9F4E2C4}, set(), "zoneentry"),
    (0x9EBD948, 168, {0x9F538AC}, {RECORDS, RECORDS + 0x38}, "foreign"),
    (0x9EC1F58, 168, {0x9F538AC}, {RECORDS, RECORDS + 0x38}, "emptyhalf"),
    (0x9EC2BAC, 168, {0x9F67970}, {RECORDS, RECORDS + 0x38}, "cardaccept"),
    (0x9EC38F8, 168, {0x9F49CA0}, {RECORDS}, "afterpair"),
]
ZERO_OR_RANDOM = {0x9F537D8, 0x9F538AC, 0x9F4E708, 0x9F4E2C4, 0x9F67970, 0x9F49CA0}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFA000000 + root * 3 + case)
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
            if kind in ("unlesscheck", "differentvalue", "withhalfword", "foreign", "emptyhalf", "cardaccept", "afterpair", "zoneentry"):
                state[4] = refptr()
                at = state[4] - base - BLOCK
                state[5] = rng.choice([0, 1])
                state[6] = rng.randrange(-2, 9) & 0xFFFFFFFF
                sl = signed(state[6])
                if kind == "withhalfword":
                    state[5] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                if rng.random() < 0.5 and kind != "withhalfword":
                    block[at + 2] = (block[at + 2] & 0xFE) | (state[5] ^ (0 if rng.random() < 0.5 else 1))
                if kind != "zoneentry":
                    sd = state[5] & 1
                    if rng.random() < 0.3:
                        put2(records, sd * 0xFAC + 0x30 + sl * 20, rd2(records, 0) & 0xE000)
                    if rng.random() < 0.45:
                        put2(records, sd * 0xFAC + 0x38 + sl * 20, 0)
                    if kind == "differentvalue" and rng.random() < 0.4:
                        nine = slotval(sd, sl)
                        h = rd2(block, at + 4)
                        put2(block, at + 4, (h & 0x803F) | (nine << 6))
                else:
                    block[at + 7] = rng.choice([0, 1, 2, 3, rng.getrandbits(8)])
                    if rng.random() < 0.5:
                        idx = block[at + 7]
                        put2(block, at + 6 + 2 * idx, (state[5] & 0xFF) | ((state[6] & 0xFF) << 8))
            elif kind == "valuequery":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                block[at + 2] = (block[at + 2] & 0xC1) | (rng.randrange(0, 10) << 1) | (block[at + 2] & 1)
                if rng.random() < 0.6:
                    sd, sl = block[at + 2] & 1, (block[at + 2] >> 1) & 0x1F
                    nine = slotval(sd, sl)
                    h = rd2(block, at + 4)
                    put2(block, at + 4, (h & 0x803F) | (nine << 6))
            elif kind == "wordbelow":
                state[4] = refptr()
                put(glob, 0x6C, rng.choice([2, 2, 2, 0, 1, rng.getrandbits(32)]))
                for pl in (0, 1):
                    if rng.random() < 0.3:
                        put(records, pl * 0xFAC, rng.choice([0, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF]))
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
                if off + T == 0x9F45B50 and oracle.rng.random() < 0.4:
                    out[2] = 0xFFFF | (oracle.rng.getrandbits(16) << 16)
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
