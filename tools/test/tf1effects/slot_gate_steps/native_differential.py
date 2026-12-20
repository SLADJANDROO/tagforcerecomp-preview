"""Ten EU slot-gate and reference helpers against original instruction words.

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
    (0x9F15E2C, 108, set(), set(), "anchor"),
    (0x9E91A50, 144, set(), {0x10D0A4, 0x10D0A6, RECORDS}, "keygate"),
    (0x9F46E7C, 152, set(), set(), "bits"),
    (0x9EC5D40, 160, set(), {RECORDS}, "valuediffers"),
    (0x9ED9ACC, 144, {0x9F465C0}, {TABLE + 0x5A8, TABLE + 0x5A4, TABLE + 0x5C0, RECORDS + 0x36}, "overrideslot"),
    (0x9EE01A8, 144, {0x9EDC8E8}, {RECORDS + 0xC}, "wordlevel"),
    (0x9F2DC54, 144, {0x9F38F00}, {RECORDS, RECORDS + 0x38}, "notify"),
    (0x9E7E3DC, 148, {0x9F679C0}, {RECORDS, RECORDS + 0x38}, "listedslot"),
    (0x9EBD428, 148, {0x9F49CD8}, {RECORDS, RECORDS + 0x38}, "slotchecked"),
    (0x9EC0C04, 148, {0x9F538AC}, {TABLE + 0x5A4, TABLE + 0x5C0}, "confirmedunless"),
]
ZERO_OR_RANDOM = {0x9F465C0, 0x9EDC8E8, 0x9F679C0, 0x9F49CD8, 0x9F538AC}
LIT = {"bits": {(0x9F46E7C - T, i): v for i, v in zip(range(0, 36, 4), (0xAAAA, 0x5555, 0xCCCC, 0x3333, 0xF0F0, 0x0F0F, 0xFF00, 0x00FF, 0xFFFF))}}
LISTED = [0x17BC, 0x19B7, 0x198F, 0x183E, 0x15AB, 0x15A7, 0x14E6]
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF, literal_lui=LIT.get(kind))
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xF8000000 + root * 3 + case)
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
            def slotval(rec, side, slot, off=0x30):
                at = side * 0xFAC + off + slot * 20
                return ((records[at + 1] >> 5) & 1) + 2 * ((rd2(records, at + 2) >> 6) & 0xFF)
            side = rng.getrandbits(1)
            if kind == "anchor":
                state[4] = refptr()
                if rng.random() < 0.4:
                    put2(block, state[4] - base - BLOCK, 0x17BC)
                if rng.random() < 0.6:
                    state[5] = rng.choice(LISTED)
            elif kind == "keygate":
                state[4] = rng.choice([0, 1, 2, 3]) if rng.random() < 0.8 else rng.getrandbits(32)
                state[5] = 0xB if rng.random() < 0.7 else rng.getrandbits(5)
                state[6] = rng.randrange(0, 0x10)
                if rng.random() < 0.7:
                    table[0x10A4] = (table[0x10A4] & 0xFE) | (state[4] & 1)
                if rng.random() < 0.4:
                    v = slotval(None, state[4] & 1, 0, 0) if False else None
                    at = (state[4] & 1) * 0xFAC + 0x120 + state[6] * 4
                    nine = ((records[at + 1] >> 5) & 1) + 2 * ((rd2(records, at + 2) >> 6) & 0xFF)
                    h = rd2(table, 0x10A6)
                    put2(table, 0x10A6, (h & 0x7F) | (nine << 7))
            elif kind == "bits":
                state[4] = rng.choice([0, 0xFFFFFFFF, 0x80000000, 1, 0xAAAAAAAA, 0x55555555, rng.getrandbits(32), rng.getrandbits(32) & rng.getrandbits(32)])
            elif kind == "valuediffers":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                state[5] = side if rng.random() < 0.7 else rng.getrandbits(1)
                block[at + 2] = (block[at + 2] & 0xFE) | (state[5] if rng.random() < 0.6 else rng.getrandbits(1))
                state[6] = 10 if rng.random() < 0.3 else rng.randrange(0, 12)
                if rng.random() < 0.2:
                    put2(records, (state[5] & 1) * 0xFAC + 0x30 + state[6] * 20, 0)
                if rng.random() < 0.5:
                    nine = slotval(None, state[5] & 1, state[6])
                    h = rd2(block, at + 4)
                    put2(block, at + 4, (h & 0x803F) | (nine << 6))
            elif kind == "overrideslot":
                state[4] = refptr()
                put(table, 0x5A8, rng.choice([0, 0, 1, rng.getrandbits(32)]))
                put(table, 0x5A4, rng.choice([0, 1, 2, 3]))
                put(table, 0x5C0, rng.randrange(0, 0x20))
                if rng.random() < 0.25:
                    at = (int.from_bytes(table[0x5A4:0x5A8], "little") & 1) * 0xFAC + 0x36 + int.from_bytes(table[0x5C0:0x5C4], "little") * 20
                    put2(records, at, 0)
            elif kind == "wordlevel":
                state[4] = refptr()
                for pl in (0, 1):
                    if rng.random() < 0.4:
                        put(records, pl * 0xFAC + 0xC, 0)
            elif kind == "notify":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[5] = rng.randrange(0, 10)
                if rng.random() < 0.3:
                    put2(records, (state[4] & 1) * 0xFAC + 0x30 + state[5] * 20, rd2(records, 0) & 0xE000)
                if rng.random() < 0.4:
                    put2(records, (state[4] & 1) * 0xFAC + 0x38 + state[5] * 20, 0)
            elif kind == "listedslot":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[5] = rng.randrange(0, 10)
                if rng.random() < 0.4:
                    put2(records, (state[4] & 1) * 0xFAC + 0x38 + state[5] * 20, 0)
            elif kind == "slotchecked":
                state[5] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[6] = rng.randrange(-3, 10) & 0xFFFFFFFF
                s6 = state[6] - (1 << 32) if state[6] >= 1 << 31 else state[6]
                if rng.random() < 0.3:
                    put2(records, (state[5] & 1) * 0xFAC + 0x30 + s6 * 20, rd2(records, 0) & 0xE000)
                if rng.random() < 0.3:
                    put2(records, (state[5] & 1) * 0xFAC + 0x38 + s6 * 20, 0)
            elif kind == "confirmedunless":
                state[4] = refptr()
                state[5] = rng.choice([0, 1])
                state[6] = rng.randrange(-3, 9) & 0xFFFFFFFF
                if rng.random() < 0.7:
                    block[state[4] - base - BLOCK + 2] = (block[state[4] - base - BLOCK + 2] & 0xFE) | state[5]
                if rng.random() < 0.5:
                    put(table, 0x5A4, state[5])
                if rng.random() < 0.5:
                    put(table, 0x5C0, state[6])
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
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
