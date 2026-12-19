"""EU reference-slot command steps against original instruction words.

A packed reference, the player records, the turn words and the override words are random guest
memory steered to both sides of every comparison (slot value, +8 / +6 halfwords, player match);
each native callee is a controlled double entered at most once, compared (registers, HI/LO,
memory) at the boundary and at exit. No original bytes are embedded here.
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
TABLE, RECORDS, BLOCK, GLOBALS = 0x10C000, 0x10E4EC, 0x113000, 0x111C00
PA, PB, ZB, EXPECTED = 0x5A0, 0x5A4, 0x5C0, 0x5D8
SP = 0x08810000
M = 0xFFFFFFFF
Q36, Q3A, RESET = 0x9F2CCB4 - T, 0x9F30664 - T, 0x9F2DCE4 - T
# (root, bytes, callee, relocated targets, kind)
ROOTS = [
    (0x9EE8668, 208, Q3A, {RECORDS, RECORDS + 0x38, GLOBALS + 0x60, GLOBALS + 0x64}, "ref"),
    (0x9EF66A4, 216, Q36, {RECORDS, RECORDS + 0x38}, "ref"),
    (0x9EF1730, 224, Q36, {RECORDS, RECORDS + 0x38, GLOBALS + 0x60}, "ref"),
    (0x9EF1A38, 216, Q36, {RECORDS, RECORDS + 0x38, TABLE + PA, TABLE + PB, TABLE + ZB, TABLE + EXPECTED}, "override"),
    (0x9F082BC, 236, RESET, {RECORDS, RECORDS + 0x36, TABLE + 0x5CC, TABLE + 0x5D0, TABLE + EXPECTED}, "block"),
    (0x9F01C28, 208, RESET, {RECORDS, RECORDS + 0x36, RECORDS + 0x38}, "trailing"),
]
for root, size, callee, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {callee}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xF0000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            table = bytearray(rng.randbytes(0x1000))
            glob = bytearray(rng.randbytes(0x100))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x100))

            def slot_nine(player, slot):
                at = (player & 1) * 0xFAC + 0x30 + slot * 20
                return ((int.from_bytes(records[at + 2:at + 4], "little") >> 6 & 0xFF) << 1) + ((records[at + 1] >> 5) & 1)

            def steer_slot(player, slot):
                at = (player & 1) * 0xFAC + 0x30 + slot * 20
                if rng.random() < 0.5:
                    records[at + 8:at + 10] = bytes(2)

            at = 0x40 + 8 * rng.randrange(4)
            player, slot = rng.getrandbits(1), rng.randrange(0, 11)
            if kind == "ref":
                nine = slot_nine(player, slot) if rng.random() < 0.8 else rng.getrandbits(9)
                hdr2 = player | (slot << 1) | (rng.getrandbits(6) << 6) | (rng.getrandbits(4) << 12)
                hdr4 = (nine << 6) | (rng.getrandbits(6))
                block[at:at + 6] = struct.pack("<HHH", rng.getrandbits(16), hdr2, hdr4)
                steer_slot(player, slot)
                state[4] = base + BLOCK + at
                glob[0x60:0x64] = rng.choice([player, player ^ 1, rng.getrandbits(32)]).to_bytes(4, "little")
            elif kind == "block":
                nine = slot_nine(player, slot) if rng.random() < 0.5 else rng.getrandbits(9)
                block[at:at + 6] = struct.pack("<HHH", rng.getrandbits(16), rng.getrandbits(16), (nine << 6) | rng.getrandbits(6))
                state[4] = base + BLOCK + at
                pick = rng.getrandbits(1)
                table[EXPECTED:EXPECTED + 4] = (nine if pick else rng.getrandbits(9)).to_bytes(4, "little")
                for blk in (0, 56):
                    bp, bz = rng.getrandbits(1), rng.randrange(0, 11)
                    table[0x5CC + blk:0x5D0 + blk] = bp.to_bytes(4, "little")
                    table[0x5D0 + blk:0x5D4 + blk] = bz.to_bytes(4, "little")
                    exp = slot_nine(bp, bz) if rng.random() < 0.8 else rng.getrandbits(9)
                    if blk == 56 or not pick:
                        table[EXPECTED + blk:EXPECTED + blk + 4] = exp.to_bytes(4, "little")
                    sat = bp * 0xFAC + 0x30 + bz * 20
                    if rng.random() < 0.5:
                        records[sat + 6:sat + 8] = bytes(2)
                    steer_slot(bp, bz)
            elif kind == "trailing":
                nine = slot_nine(player, slot) if rng.random() < 0.8 else rng.getrandbits(9)
                off21 = 0x40
                block[off21 + 20:off21 + 22] = struct.pack("<H", nine | (rng.getrandbits(7) << 9))
                block[off21 + 21] = (block[off21 + 21] & 0xC1) | (player << 1) | (slot << 2) & 0x3E
                at2 = player * 0xFAC + 0x30 + slot * 20
                if rng.random() < 0.5:
                    records[at2 + 6:at2 + 8] = bytes(2)
                steer_slot(player, slot)
                state[4] = base + BLOCK + off21
            else:
                block[at:at + 2] = rng.randbytes(2)
                state[4] = base + BLOCK + at
                pa, pb, zb = rng.getrandbits(1), rng.getrandbits(1), rng.randrange(0, 11)  # the original indexes by 1 - A player without a bound
                table[PA:PA + 4] = (pa & M).to_bytes(4, "little")
                table[PB:PB + 4] = pb.to_bytes(4, "little")
                table[ZB:ZB + 4] = zb.to_bytes(4, "little")
                opposite = (1 - pa) & M
                if opposite in (0, 1):
                    exp = slot_nine(pb, zb) if rng.random() < 0.8 else rng.getrandbits(9)
                    table[EXPECTED + 56 * opposite:EXPECTED + 56 * opposite + 4] = exp.to_bytes(4, "little")
                steer_slot(pb, zb)
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n == 0, "each callee runs at most once"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, "reference slot comparisons PASS", flush=True)
    o.require_coverage()
