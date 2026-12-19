"""EU per-zone slot property (09F43470) against original instruction words.

Player records, request words and override entries are random guest memory steered
to both sides of every comparison; the two native callees (player-state bit and
field-card effect check) are controlled doubles entered at most once, compared
(registers, HI/LO, memory) at the boundary and at exit. No original bytes are
embedded here.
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
a = p.parse_args()
T = 0x9E6B800
TABLE, RECORDS, ENABLED = 0x10C000, 0x10E4EC, 0x110000
W_PLAYER, W_ZONE, W_LOCAL = TABLE + 0x5A0, TABLE + 0x5BC, TABLE + 0x84
SP = 0x08810000
M = 0xFFFFFFFF
STATE_BIT, EFFECT = 0x9F55CDC - T, 0x9F4670C - T
root, size = 0x9F43470 - T, 500
targets = {RECORDS, RECORDS + 0x38, RECORDS + 0xDF0, W_PLAYER, W_ZONE, W_LOCAL, TABLE + 0x664, TABLE + 0x678, ENABLED + 0x444}
o = CallerOracle(a.prx, a.library, (root, size), {STATE_BIT, EFFECT}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
for base in (0x09E6B800, 0x09000000):
    for case in range(a.cases):
        rng = random.Random(0xAA000000 + case)
        state = [rng.getrandbits(32) for _ in range(34)]
        state[0], state[29], state[31] = 0, SP, STOP
        table = bytearray(rng.randbytes(0x1000))
        records = bytearray(rng.randbytes(0x2400))
        player = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
        zone = rng.choice([11, 12, 13, 14, 15, 15, 13, rng.randrange(-3, 31), rng.randrange(0, 11)])
        if zone in (13, 15):
            index = rng.randrange(0, 100)
        elif zone in (11, 12, 14):
            index = rng.getrandbits(32)
        elif zone < 11 and rng.random() < 0.7:
            index = max(rng.randrange(-zone, 11 - zone), -zone - 2)
        else:
            index = rng.randrange(0, 40)
        state[4], state[5], state[6] = player, zone & M, index & M
        if rng.random() < 0.5:
            table[0x5A0:0x5A4] = (player & M).to_bytes(4, "little")
        if rng.random() < 0.5:
            table[0x5BC:0x5C0] = (zone & M).to_bytes(4, "little")
        if rng.random() < 0.5:
            table[0x84:0x88] = (player & M).to_bytes(4, "little")
        enabled = bytearray(rng.randbytes(0x600))
        if zone == 15 and rng.random() < 0.8:
            half = rng.choice([0x40, 0x80, rng.getrandbits(8)]) | (rng.getrandbits(8) << 8)
            at = (player & 1) * 0xFAC + 0xDF0 + 2 * index
            records[at:at + 2] = half.to_bytes(2, "little")
        regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + RECORDS - 0x100, rng.randbytes(0x100)),
                   (base + RECORDS, bytes(records)), (base + ENABLED, bytes(enabled))]

        def controlled(oracle, off, before):
            n = oracle.counts.get(off, 0)
            oracle.counts[off] = n + 1
            assert n == 0, "each callee runs at most once"
            out = before[:]
            for r in (1, *range(2, 16), 24, 25, 32, 33):
                out[r] = oracle.rng.getrandbits(32)
            if oracle.rng.random() < 0.5:
                out[2] = oracle.rng.choice([0, 1])
            return out

        o.compare(base, case, state, regions, controlled)
print(hex(root + T), a.cases * 2, "zone slot property comparisons PASS", flush=True)
# Statically unreachable words of the original: delay-slot copies and stubs that
# follow an unconditional branch; no branch targets them.
o.require_coverage(unreachable={0x48, 0x4C, 0x50, 0x54, 0xB8, 0xBC, 0xC0, 0xC4, 0x110, 0x114, 0x118, 0x11C, 0x12C, 0x164, 0x1B8})
