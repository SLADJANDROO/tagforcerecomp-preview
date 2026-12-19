"""Three EU slot accessors and one card-id gate against original instruction words.

Player records, the override words and their card entries are random guest memory
steered to both sides of every comparison; zones, indices and players cover the
array zones 11..15, field-slot indices, the override pair and out-of-range values.
The originals call nothing. No original bytes are embedded here.
"""

import argparse, random, struct, sys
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
TABLE, RECORDS = 0x10C000, 0x10E4EC
W_PLAYER, W_ZONE = TABLE + 0x5A0, TABLE + 0x5BC
SP = 0x08810000
M = 0xFFFFFFFF
IDS = [0x1992, 0x150A, 0x1636, 0x1284, 0x1281, 0x1645, 0x185C, 0x1522, 0x1466, 0x147C, 0x12AC, 0x1234, 0, M]
# (root, bytes, targets, kind)
ROOTS = [
    (0x9F42FA8, 424, {RECORDS, W_PLAYER, W_ZONE, TABLE + 0x664, TABLE + 0x678}, "slot"),
    (0x9F43150, 592, {RECORDS, W_PLAYER, W_ZONE, TABLE + 0x664, TABLE + 0x678}, "slot"),
    (0x9F433A0, 208, {RECORDS + 0x36, W_PLAYER, W_ZONE, TABLE + 0x664, TABLE + 0x678}, "slot"),
    (0x9E72150, 476, set(), "id"),
]
for root, size, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), set(), targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xEF000000 + root * 11 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            table = bytearray(rng.randbytes(0x1000))
            records = bytearray(rng.randbytes(0x2400))
            if kind == "id":
                state[4] = rng.choice(IDS) if rng.random() < 0.8 else rng.getrandbits(32)
                state[5] = rng.choice([0, 1, 2, rng.getrandbits(32)])
            else:
                player = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                zone = rng.choice([11, 12, 13, 14, 15, rng.randrange(-3, 31), rng.randrange(0, 11)])
                if 11 <= zone <= 15:
                    index = rng.randrange(0, 100)
                elif rng.random() < 0.5:
                    index = rng.randrange(-zone, 11 - zone) if zone < 11 else rng.randrange(0, 40)
                    index = max(index, -zone - 2)
                else:
                    index = rng.randrange(0, 40)
                if not (11 <= zone <= 15) and zone + index < 11 and zone + index < -2:
                    index = -2 - zone
                state[4], state[5], state[6] = player, zone & M, index & M
                if rng.random() < 0.5:
                    table[0x5A0:0x5A4] = (player & M).to_bytes(4, "little")
                if rng.random() < 0.5:
                    table[0x5BC:0x5C0] = (zone & M).to_bytes(4, "little")
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + RECORDS - 0x100, rng.randbytes(0x100)),
                       (base + RECORDS, bytes(records))]
            o.compare(base, case, state, regions, None)
    print(hex(root + T), a.cases * 2, "slot accessor comparisons PASS", flush=True)
    o.require_coverage()
