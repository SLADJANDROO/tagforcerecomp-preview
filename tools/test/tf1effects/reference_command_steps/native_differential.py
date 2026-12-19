"""Two EU reference-validating command steps against original instruction words.

A packed reference, the player records and the target-override words are random
guest memory steered to both sides of every comparison (flag, slot value, kind,
player, id class); the native callees are controlled doubles entered at most once,
compared (registers, HI/LO, memory) at the boundary and at exit. No original bytes
are embedded here.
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
TABLE, RECORDS, BLOCK = 0x10C000, 0x10E4EC, 0x113000
PA, ZA = 0x5A0, 0x5BC
SP = 0x08810000
M = 0xFFFFFFFF
IDS = [6812, 6219, 6159, 6143, 5794, 4675, 100, 0, 6000]
# (root, bytes, callees)
ROOTS = [
    (0x9EF0A24, 320, {0x9F459DC - T, 0x9F2CCE4 - T}, "A"),
    (0x9EE7540, 324, {0x9F0E974 - T, 0x9F2CCB4 - T}, "B"),
]
for root, size, callees, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    targets = {RECORDS, TABLE + PA, TABLE + ZA}
    o = CallerOracle(a.prx, a.library, (root, size), callees, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xC0000000 + root * 5 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            table = bytearray(rng.randbytes(0x1000))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x100))
            player, slot = rng.getrandbits(1), rng.randrange(0, 11)
            at = 0x40 + 8 * rng.randrange(4)
            at2 = (player * 0xFAC) + 0x30 + slot * 20
            slot_value = ((int.from_bytes(records[at2 + 2:at2 + 4], "little") >> 6 & 0xFF) << 1) + ((records[at2 + 1] >> 5) & 1)
            value = slot_value if rng.random() < 0.8 else rng.getrandbits(9)
            kindv = rng.choice([18, 19, 20, 20, rng.getrandbits(6)])
            hdr2 = (player | (slot << 1) | (kindv << 6) | (rng.getrandbits(16) & 0xF000)) & 0xFFFF
            flag = 0 if rng.random() < 0.8 else 1
            hdr4 = (value << 6) | (flag << 2) | (rng.getrandbits(16) & 0x3B)
            cid = rng.choice(IDS) if rng.random() < 0.8 else rng.getrandbits(16)
            block[at:at + 6] = struct.pack("<HHH", cid, hdr2, hdr4 & 0xFFFF)
            state[4] = base + BLOCK + at
            table[PA:PA + 4] = (rng.choice([player, player ^ 1, rng.getrandbits(32)])).to_bytes(4, "little")
            table[ZA:ZA + 4] = rng.getrandbits(32).to_bytes(4, "little")
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + RECORDS - 0x100, rng.randbytes(0x100)),
                       (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n == 0, "each callee runs at most once"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                out[2] = oracle.rng.choice([0, 0, 1, out[2]])
                if off == 0x9F0E974 - T:
                    # the resolver also writes its output word through argument 2
                    oracle.write(before[6] & M, oracle.rng.randbytes(4))
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, "reference command comparisons PASS", flush=True)
    o.require_coverage()
