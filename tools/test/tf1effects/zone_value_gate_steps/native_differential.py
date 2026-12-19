"""Ten small EU zone-value, gate and request helpers against original instruction words.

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
SPELL = RECORDS + 0x30 + 10 * 20
ROOTS = [
    (0x9E9CEC8, 124, {0x9F4B01C, 0x9E8F790}, {RECORDS}, "zone13"),
    (0x9E9CF44, 124, {0x9F4B0A8, 0x9E8F790}, {RECORDS}, "zone12"),
    (0x9F03660, 120, {0x9EE3B7C}, {RECORDS, RECORDS + 0x100}, "spell"),
    (0x9F04010, 128, {0x9E9964C}, {RECORDS, RECORDS + 0x100}, "spell"),
    (0x9EE1E54, 136, {0x9F49A94}, {RECORDS + 0x34}, "occupied"),
    (0x9F659B4, 100, {0x9F65940}, set(), "entry"),
    (0x9F27560, 124, set(), set(), "kind"),
    (0x9E9CFC0, 40, {0x9EB5640}, set(), "plain"),
    (0x9F605D8, 124, {0x9F4A214, 0x9F2F408}, {RECORDS}, "packed"),
]
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF,
                   literal_lui={(root, 1): 0x8000, (root, 3): 0x50} if kind == "plain" else {})
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xF5000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 0x1F][(case // 3 + 3 * j) % 8] for j in range(8)]
            table = bytearray(rng.randbytes(0x1000))
            glob = bytearray(rng.randbytes(0x100))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x100))
            ret_value = {}
            if kind in ("zone13", "zone12"):
                ret_value[0x9F4B01C if kind == "zone13" else 0x9F4B0A8] = rng.choice([rng.randrange(0, 0x30), rng.randrange(0, 0x30), 0xFFFFFFFF - rng.randrange(0, 3), 0x80000000])
            elif kind == "spell":
                ref = base + BLOCK + 4 * rng.randrange(0, 0x10)
                state[4] = ref
                owner = block[ref - base - BLOCK + 2] & 1
                at = owner * 0xFAC + 0x30 + 10 * 20
                if rng.random() < 0.3:
                    records[at + 8:at + 10] = bytes(2)
                card = 0x175E if root + T == 0x9F03660 else 0x169F
                if rng.random() < 0.6:
                    hw = int.from_bytes(records[at:at + 2], "little")
                    records[at:at + 2] = ((hw & 0xE000) | card).to_bytes(2, "little")
            elif kind == "occupied":
                state[4] = base + BLOCK + 2 * rng.randrange(0, 0x30)
                if rng.random() < 0.25:
                    state[5] = 0
                ref = state[4] - base - BLOCK
                owner, slot = block[ref + 2] & 1, (block[ref + 2] >> 1) & 0x1F
                at = owner * 0xFAC + 0x30 + slot * 20 + 4
                if rng.random() < 0.4:
                    records[at:at + 2] = bytes(2)
            elif kind == "entry":
                state[5] = rng.choice([0, 0x10000, rng.randrange(0, 5), rng.getrandbits(32)])
                ptr = rng.choice([0, base + BLOCK + 4 * rng.randrange(0, 0x10)])
                ret_value[0x9F65940] = ptr
            elif kind == "kind":
                state[4] = base + BLOCK + 2 * rng.randrange(0, 0x30)
                at = state[4] - base - BLOCK
                if rng.random() < 0.8:
                    block[at + 2] = (block[at + 2] & 0xF0) | rng.choice([6, 7, 0xA, 0xB, 2, rng.getrandbits(4)])
                if rng.random() < 0.5:
                    block[at:at + 2] = (0x1598).to_bytes(2, "little")
            elif kind == "packed":
                state[4] = base + BLOCK + 4 * rng.randrange(0, 0x10)
                kindbyte = rng.choice([0x0E, 0x0E, rng.getrandbits(8)])
                ret_value[0x9F4A214] = rng.randrange(0, 0x30) << 16 | kindbyte << 8 | rng.getrandbits(8)
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n == 0, "each callee runs at most once"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if off + T in ret_value:
                    out[2] = ret_value[off + T]
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
