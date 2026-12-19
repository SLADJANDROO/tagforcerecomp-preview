"""EU override-pair gate (09E9DFCC) against original instruction words.

The override words, player records and the per-id selector bytes are random guest
memory steered so that each comparison is met and missed in turn. The original calls
nothing. No original bytes are embedded here.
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
TABLE, RECORDS = 0x10C000, 0x10E4EC
PA, PB, ZA, ZB, SKIP = 0x5A0, 0x5A4, 0x5BC, 0x5C0, 0x5A8
EXP_A, SEL_A, EXP_B, SEL_B = 0x68C, 0x690, 0x694, 0x6A8
SP = 0x08810000
root, size = 0x9E9DFCC - T, 340
targets = {RECORDS, TABLE + PA, TABLE + PB, TABLE + ZA, TABLE + ZB, TABLE + SKIP, TABLE + EXP_A, TABLE + SEL_A,
           TABLE + EXP_B, TABLE + SEL_B}
o = CallerOracle(a.prx, a.library, (root, size), set(), targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)


def put(buf, off, value):
    buf[off:off + 4] = (value & 0xFFFFFFFF).to_bytes(4, "little")


for base in (0x09E6B800, 0x09000000):
    for case in range(a.cases):
        rng = random.Random(0xB0000000 + case)
        state = [rng.getrandbits(32) for _ in range(34)]
        state[0], state[29], state[31] = 0, SP, STOP
        table = bytearray(rng.randbytes(0x1000))
        records = bytearray(0x3000)
        records[:] = rng.randbytes(0x3000)
        player_a, player_b = rng.getrandbits(32), rng.getrandbits(32)
        zone_a, zone_b = rng.randrange(0, 11), rng.randrange(0, 11)
        put(table, PA, player_a)
        put(table, PB, player_b)
        put(table, ZA, zone_a)
        put(table, ZB, zone_b)
        put(table, SKIP, rng.choice([0, 0, 0, 1, rng.getrandbits(32)]))

        def nine(player, zone):
            at = (player & 1) * 0xFAC + 0x30 + zone * 20
            low = (records[at + 1] >> 5) & 1
            return ((int.from_bytes(records[at + 2:at + 4], "little") >> 6 & 0xFF) << 1) + low

        # expected word: meet the slot's value most of the time; index must stay in mapped bytes
        ea = nine(player_a, zone_a) if rng.random() < 0.8 else rng.randrange(0, 400)
        eb = nine(player_b, zone_b) if rng.random() < 0.8 else rng.randrange(0, 400)
        put(table, EXP_A, ea)
        put(table, EXP_B + 4 * zone_b, eb)

        def selector_of(index):
            return (records[0x1F6C + 1 + index * 4] >> 5) & 3

        put(table, SEL_A, selector_of(ea) if rng.random() < 0.7 and ea < 512 else rng.randrange(0, 4))
        put(table, SEL_B + 4 * zone_b, selector_of(eb) if rng.random() < 0.7 and eb < 512 else rng.randrange(0, 4))
        regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + RECORDS - 0x100, rng.randbytes(0x100)),
                   (base + RECORDS, bytes(records))]
        o.compare(base, case, state, regions, None)
print(hex(root + T), a.cases * 2, "override pair gate comparisons PASS", flush=True)
o.require_coverage()
