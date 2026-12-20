"""Ten EU slot card gates against original instruction words.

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
    (0x9E7E29C, 164, {0x9F67960, 0x9E6E9F4}, {RECORDS, RECORDS + 0x38}, "classcode"),
    (0x9E87498, 164, {0x9F4DA90}, {RECORDS + 0xC, 0x10F4A4, RECORDS}, "withinscale"),
    (0x9EC56F4, 164, {0x9F538AC, 0x9F537D8}, {RECORDS}, "pairslot"),
    (0x9EE1BD8, 164, {0x9F4DC3C, 0x9ED3044}, {0xFC310, RECORDS + 0x10}, "tableword"),
    (0x9ED4424, 168, {0x9ED2FA4}, {RECORDS + 0x10, RECORDS + 0xC}, "countword"),
    (0x9E9CE20, 168, {0x9F54BF0, 0x9ED12E0}, {RECORDS}, "zonepacket"),
    (0x9EC3670, 168, {0x9F67960, 0x9F537D8}, {RECORDS}, "classpair"),
    (0x9ED6710, 168, {0x9F538AC, 0x9F537D8}, {TABLE + 0x5A0, TABLE + 0x5BC}, "selection"),
    (0x9F49D70, 168, {0x9F67910, 0x9F49CD8}, {RECORDS}, "slotkind"),
    (0x9F0DC84, 176, {0x9F4E3B0, 0x9F467F0}, {RECORDS + 0x18, RECORDS + 0x10}, "ownerstate"),
]
ZERO_OR_RANDOM = {0x9F538AC, 0x9F537D8, 0x9F67960, 0x9E6E9F4, 0x9F4DC3C, 0x9ED3044, 0x9ED2FA4, 0x9F49CD8, 0x9F4E3B0, 0x9F467F0}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, literal_lui={(root, 6): 0x8000, (root, 8): 0x4E} if kind == "zonepacket" else None, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFF000000 + root * 3 + case)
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
            tbl = bytearray(rng.randbytes(0x200))
            t2 = bytearray(rng.randbytes(0x200))
            ret_value = {}
            def setkind(at, k):
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | (k << 6))
            def slotid(side, slot, zero=0.3, special=None):
                at = (side & 1) * 0xFAC + 0x30 + slot * 20
                if rng.random() < zero:
                    put2(records, at, 0)
                elif special is not None and rng.random() < 0.4:
                    put2(records, at, special)
            if kind == "classcode":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[5] = rng.randrange(0, 10)
                slotid(state[4], state[5], 0.0, 0x118A)
                put2(records, (state[4] & 1) * 0xFAC + 0x38 + state[5] * 20, 0 if rng.random() < 0.4 else rng.getrandbits(16))
            elif kind == "withinscale":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC, rng.choice([0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(12)]))
                    put(records, pl * 0xFAC + 0xC, rng.choice([0, rng.getrandbits(8), rng.getrandbits(32)]))
            elif kind in ("pairslot", "classpair"):
                state[4] = rng.getrandbits(32)
                state[5] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[6] = rng.randrange(0, 10)
                slotid(state[5], state[6], 0.3)
            elif kind == "tableword":
                state[4] = refptr()
                state[5] = rng.getrandbits(32)
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([0x23, rng.getrandbits(6), rng.getrandbits(6)]))
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0x10, 0 if rng.random() < 0.4 else rng.getrandbits(32))
            elif kind == "countword":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0x10, rng.choice([0, 1, 2, 3, rng.getrandbits(32)]))
                    put(records, pl * 0xFAC + 0xC, 0 if rng.random() < 0.5 else rng.getrandbits(32))
                ret_value[0x9ED2FA4] = rng.choice([0, 1, 2, 3, 0xFFFFFFFF, rng.getrandbits(32)])
            elif kind == "zonepacket":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[5] = rng.getrandbits(32)
                ret_value[0x9F54BF0] = rng.choice([0xFFFFFFFF, 0x80000000, rng.randrange(0, 20), rng.randrange(0, 20)])
            elif kind == "selection":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                setkind(at, rng.choice([0x12, 0x13, 0x12, rng.getrandbits(6)]))
                owner = block[at + 2] & 1
                put(table, 0x5A0, rng.choice([owner ^ 1, owner ^ 1, owner, rng.getrandbits(32)]))
                put(table, 0x5BC, rng.getrandbits(32))
            elif kind == "slotkind":
                state[4] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[5] = rng.randrange(0, 10)
                ret_value[0x9F67910] = rng.choice([8, 7, 0, 1, 8, 7, rng.getrandbits(32)])
            elif kind == "ownerstate":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                block[at + 3] = (block[at + 3] & 0xCF) | ((0 if rng.random() < 0.5 else rng.getrandbits(2)) << 4)
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0x18, 0 if rng.random() < 0.4 else rng.getrandbits(32))
                    put(records, pl * 0xFAC + 0x10, 0 if rng.random() < 0.4 else rng.getrandbits(32))
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block)), (base + 0x10AF00, bytes(tbl)), (base + 0x10D800, bytes(t2))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < 2, "each callee runs at most twice"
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
